/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_region.h"
#include "irq.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
#include "process.h"
#include "user32_internal.h"

/*
 * Bitmaps, memory DCs, blits and DIBs (Q34BMP, ADR-139..141). The rules are
 * kernel/gfx/bitmap's; this is where a program's handles, DCs and memory
 * meet them.
 */

#define DIB_ROW_MAX 8192U
#define DIB_DEPTHS_OK(bits)                                                                        \
    ((bits) == 1U || (bits) == 4U || (bits) == 8U || (bits) == 16U || (bits) == 24U ||             \
     (bits) == 32U)
#define BITMAP_WIDTH_MAX 4096

/* Rows are taken one by one, so a bitmap is as high as 16 bits can say (PROVISIONAL). */
#define BITMAP_HEIGHT_MAX 0x7FFF

/* A DIB a program handed over: header and colour table copied in, its bits left where they are. */
typedef struct Dib
{
    uint32_t width;
    uint32_t height;
    bool top_down;
    uint32_t bits;
    uint32_t stride;
    uint32_t colors;
    gfx_fields_t fields;
    /* BI_RLE8 or BI_RLE4 for a compressed DIB, whose stream is image_size bytes; else BI_RGB. */
    uint32_t compression;
    uint32_t image_size;
    /* Where the colour table ends, which is where a packed DIB's bits start. */
    uint32_t header_bytes;
    GfxColor table[GFX_DIB_TABLE_MAX];
} Dib;

static Dib dib;
static uint8_t row[DIB_ROW_MAX];

/* The colours one call has looked for in the table of the rows it writes. */
static GfxFoundColors found;

/* A compressed DIB's rows, decoded once for the call that reads them (dib_unpack, dib_done). */
static PhysRange unpacked_range;
static const uint8_t *unpacked;

static GuiGdiObjects *objects(void)
{
    return &user32_desktop()->gdi;
}

static bool bitmap_info(uint32_t handle, GuiGdiObject *object_out)
{
    return gui_gdi_find(objects(), handle, object_out) && object_out->kind == GuiGdiBitmap;
}

/* Planes times bits: what a pixel of the bitmap can hold. */
static uint32_t depth_of(const GuiGdiBitmapInfo *info)
{
    return info->section ? info->section_bpp : info->planes * info->bits;
}

static bool is_mono(const GuiGdiBitmapInfo *info)
{
    return depth_of(info) == 1U;
}

bool gdi32_holds_mono(const GuiDc *dc)
{
    GuiGdiObject object;

    return dc->memory && bitmap_info(dc->bitmap, &object) && is_mono(&object.bitmap);
}

/* The table a DDB's indexes name: black and white, the VGA colours, or the 3-3-2 cube. */
static GfxRowFormat ddb_format(const GuiGdiBitmapInfo *info, GfxColor table[GFX_DIB_TABLE_MAX])
{
    GfxRowFormat format = {depth_of(info), table, gfx_dib_default_table(depth_of(info), table),
                           GfxFieldsNone};

    return format;
}

/*
 * The masks after a BI_BITFIELDS header, if they are ones Windows 95 takes:
 * 5-6-5 or 5-5-5 at 16 bits, 8-8-8 at 32; blue highest is refused (Q52BMP2
 * fields, bgr).
 */
static bool dib_fields(const void *info, uint32_t header_size, uint32_t bits,
                       gfx_fields_t *fields_out)
{
    uint32_t masks[3];

    if (!process_copy_in(masks, (const uint8_t *) info + header_size, sizeof(masks))) {
        return false;
    }
    if (bits == 16U && masks[0] == 0xF800U && masks[1] == 0x07E0U && masks[2] == 0x001FU) {
        *fields_out = GfxFields565;
    } else if (bits == 16U && masks[0] == 0x7C00U && masks[1] == 0x03E0U && masks[2] == 0x001FU) {
        *fields_out = GfxFields555;
    } else if (bits == 32U && masks[0] == 0xFF0000U && masks[1] == 0x00FF00U &&
               masks[2] == 0x0000FFU) {
        *fields_out = GfxFields888;
    } else {
        return false;
    }

    return true;
}

/*
 * The colour table after a header of @p header_size bytes: with
 * DIB_PAL_COLORS every entry is an index into @p palette, the one the DC
 * holds, or with none the default palette's twenty colours (Q34BMP palcol);
 * otherwise each is blue, green, red and, after a BITMAPINFOHEADER, a byte of
 * nothing.
 */
static bool dib_table(const void *info, uint32_t header_size, uint32_t usage,
                      uint32_t rgb_entry_bytes, DWORD palette, Dib *out)
{
    uint32_t entry_bytes = usage == DIB_PAL_COLORS ? 2U : rgb_entry_bytes;
    /* Colours in a table lie as a row's pixels do at 24 or 32 bits. */
    GfxRowFormat entries = {rgb_entry_bytes * 8U, NULL, 0, GfxFieldsNone};

    if (!process_copy_in(row, (const uint8_t *) info + header_size, out->colors * entry_bytes)) {
        return false;
    }
    if (usage != DIB_PAL_COLORS) {
        gfx_row_read_run(row, 0, out->colors, &entries, out->table);
    }
    for (uint32_t index = 0; usage == DIB_PAL_COLORS && index < out->colors; index++) {
        uint32_t entry = (uint32_t) row[index * 2U] | ((uint32_t) row[index * 2U + 1U] << 8);

        out->table[index] = gdi32_palette_color(palette, entry);
    }
    out->header_bytes = header_size + out->colors * entry_bytes;

    return true;
}

/*
 * A DIB with the OS/2 1.x header: 12 bytes of size, 16-bit width and height,
 * planes and depth, always bottom up and never compressed, and a table of
 * three-byte entries. Windows 95 takes it wherever a DIB is taken, and most
 * of the cards in NT 4.0's CARDS.DLL are kept that way.
 */
static bool dib_read_core(const void *info, uint32_t usage, DWORD palette, Dib *out)
{
    BITMAPCOREHEADER core;

    if (!process_copy_in(&core, info, sizeof(core)) || core.bcWidth == 0 || core.bcHeight == 0 ||
        core.bcWidth > BITMAP_WIDTH_MAX || core.bcHeight > BITMAP_HEIGHT_MAX ||
        !DIB_DEPTHS_OK(core.bcBitCount)) {
        return false;
    }

    out->fields = GfxFieldsNone;
    out->compression = BI_RGB;
    out->width = core.bcWidth;
    out->top_down = false;
    out->height = core.bcHeight;
    out->bits = core.bcBitCount;
    out->stride = gfx_dib_stride(out->width, out->bits);
    out->colors = out->bits <= 8U ? 1U << out->bits : 0U;
    if (out->stride > DIB_ROW_MAX) {
        return false;
    }

    return dib_table(info, sizeof(core), usage, 3U, palette, out);
}

/*
 * A DIB's header and colour table: BI_RGB, or BI_BITFIELDS with masks
 * dib_fields takes, or the OS/2 header dib_read_core reads; DIB_PAL_COLORS
 * indexes @p palette, the DC's.
 */
static bool dib_read(const void *info, uint32_t usage, DWORD palette, Dib *out)
{
    BITMAPINFOHEADER header;
    DWORD size;

    if (!process_copy_in(&size, info, sizeof(size))) {
        return false;
    }
    if (size == sizeof(BITMAPCOREHEADER)) {
        return dib_read_core(info, usage, palette, out);
    }
    if (!process_copy_in(&header, info, sizeof(header)) || header.biSize < sizeof(header) ||
        header.biWidth <= 0 || header.biHeight == 0 || header.biWidth > BITMAP_WIDTH_MAX ||
        header.biHeight > BITMAP_HEIGHT_MAX || header.biHeight < -BITMAP_HEIGHT_MAX ||
        !DIB_DEPTHS_OK(header.biBitCount)) {
        return false;
    }

    out->fields = GfxFieldsNone;
    out->compression = BI_RGB;
    if (header.biCompression == BI_BITFIELDS) {
        if (!dib_fields(info, header.biSize, header.biBitCount, &out->fields)) {
            return false;
        }
    } else if ((header.biCompression == BI_RLE8 && header.biBitCount == 8U) ||
               (header.biCompression == BI_RLE4 && header.biBitCount == 4U)) {
        /* A compressed DIB is bottom up, and says how long its stream is. */
        if (header.biHeight < 0 || header.biSizeImage == 0) {
            return false;
        }
        out->compression = header.biCompression;
        out->image_size = header.biSizeImage;
    } else if (header.biCompression != BI_RGB) {
        return false;
    }

    out->width = (uint32_t) header.biWidth;
    out->top_down = header.biHeight < 0;
    out->height = (uint32_t) (out->top_down ? -header.biHeight : header.biHeight);
    out->bits = header.biBitCount;
    out->stride = gfx_dib_stride(out->width, out->bits);
    out->colors = 0;
    if (out->bits <= 8U) {
        uint32_t most = 1U << out->bits;

        out->colors = header.biClrUsed != 0 && header.biClrUsed < most ? header.biClrUsed : most;
    }
    if (out->stride > DIB_ROW_MAX) {
        return false;
    }

    if (!dib_table(info, header.biSize, usage, 4U, palette, out)) {
        return false;
    }
    if (out->fields != GfxFieldsNone) {
        out->header_bytes = header.biSize + 3U * sizeof(uint32_t);
    }

    return true;
}

static GfxRowFormat dib_format(const Dib *source)
{
    GfxRowFormat format = {source->bits, source->table, source->colors, source->fields};

    return format;
}

/*
 * A compressed DIB's stream read in and decoded into rows as BI_RGB holds
 * them, in frames taken until dib_done; nothing to do for any other DIB. A
 * stream that cannot be read, or that ends inside a run, answers false
 * (PROVISIONAL: Windows 95 may draw what it decoded until then).
 */
static bool dib_unpack(const Dib *source, const void *bits)
{
    VmSpace *space = process_space();
    uint32_t rows_size = source->stride * source->height;

    if (source->compression == BI_RGB) {
        return true;
    }
    if (space == NULL || source->image_size > UINT32_MAX - rows_size ||
        phys_allocate_aligned_range(space->allocator, rows_size + source->image_size,
                                    PHYS_FRAME_SIZE, &unpacked_range) != PhysOk) {
        return false;
    }

    uint8_t *rows = phys_to_virt(unpacked_range.base);
    uint8_t *stream = rows + rows_size;
    bool decoded = process_copy_in(stream, bits, source->image_size);

    if (decoded) {
        irq_window_enter();
        memset(rows, 0, rows_size);
        decoded = gfx_rle_decode(stream, source->image_size, source->bits, source->width,
                                 source->height, rows, source->stride);
        irq_window_leave();
    }
    if (!decoded) {
        phys_release_range(space->allocator, unpacked_range);
        return false;
    }
    unpacked = rows;

    return true;
}

static void dib_done(void)
{
    VmSpace *space = process_space();

    if (unpacked != NULL && space != NULL) {
        phys_release_range(space->allocator, unpacked_range);
    }
    unpacked = NULL;
}

/* Scan @p scan of a DIB's bits, which counts up from the bottom row of a bottom-up one. */
static bool dib_scan(const Dib *source, const void *bits, uint32_t scan)
{
    if (source->compression != BI_RGB) {
        if (unpacked == NULL) {
            return false;
        }
        memcpy(row, unpacked + scan * source->stride, source->stride);
        return true;
    }

    return process_copy_in(row, (const uint8_t *) bits + scan * source->stride, source->stride);
}

/* The row a DIB's scan lands on, top row first; and the scan that lands on a row. */
static uint32_t dib_row_of(const Dib *source, uint32_t scan)
{
    return source->top_down ? scan : source->height - 1U - scan;
}

/* What a drawing that reads @p read of a DIB can have of it. */
static GfxRect dib_part(const Dib *source, GfxRect read)
{
    return gfx_rect_intersect(read,
                              gfx_rect(0, 0, (int32_t) source->width, (int32_t) source->height));
}

/*
 * A part of a DIB decoded, from the bits of its scans first .. first + count
 * - 1, into a scratch surface as large as the part, top row first; the rows
 * of it that the bits do not hold, or that cannot be read, are black.
 */
static bool dib_surface(const Dib *source, const void *bits, uint32_t first, uint32_t count,
                        GfxRect part, PhysRange *range_out, GfxSurface *surface_out)
{
    GfxRowFormat format = dib_format(source);
    uint32_t width = (uint32_t) (part.right - part.left);
    uint32_t height = (uint32_t) (part.bottom - part.top);

    if (!dib_unpack(source, bits)) {
        return false;
    }
    if (!user32_scratch(width, height, range_out, surface_out)) {
        dib_done();
        return false;
    }
    irq_window_enter();
    for (uint32_t y = 0; y < height; y++) {
        GfxColor *pixels = gfx_surface_row(surface_out, y);
        uint32_t scan = dib_row_of(source, (uint32_t) part.top + y);

        if (scan >= first && scan - first < count && dib_scan(source, bits, scan - first)) {
            gfx_row_read_run(row, (uint32_t) part.left, width, &format, pixels);
        } else {
            memset(pixels, 0, width * GFX_BYTES_PER_PIXEL);
        }
    }
    irq_window_leave();
    dib_done();

    return true;
}

/* ---- brushes ----------------------------------------------------------------- */

/*
 * The DC's brush as a blit lays it: solid, as a hatch past the last one is
 * (Q113GDI hatch6); hatched over the background colour (also in TRANSPARENT
 * mode, Q34BMP hatch_t); or a pattern, whose monochrome bits take the DC's
 * text colour for 0 and background colour for 1 (Q34BMP mpat). The origin
 * is where the brush was realized, on the surface of the DC it was realized
 * in, or the DC's own for a brush never selected, in device coordinates: a
 * window DC's count from its client's corner (Q52BMP2 origin window).
 */
bool gdi32_brush(const GuiDc *dc, uint32_t handle, GfxBrush *brush_out)
{
    GuiGdiObject object;
    uint8_t rows[GFX_PATTERN_SIZE];

    if (!gui_gdi_find(objects(), handle, &object) || object.kind != GuiGdiBrush ||
        !object.visible) {
        return false;
    }

    GfxColor color = gdi32_drawn_color(dc, object.color);

    if (object.pattern) {
        static const uint8_t halftone[GFX_PATTERN_SIZE] = {0xAA, 0x55, 0xAA, 0x55,
                                                           0xAA, 0x55, 0xAA, 0x55};

        gfx_brush_bits(brush_out, halftone, dc->background_color, dc->text_color);
    } else if (object.style == GUI_BS_HATCHED && gfx_hatch_rows(object.hatch, rows)) {
        gfx_brush_bits(brush_out, rows, color, dc->background_color);
    } else if (object.pattern_bitmap != 0) {
        GuiGdiObject copy;
        GfxSurface surface;

        if (!bitmap_info(object.pattern_bitmap, &copy) ||
            !user32_bitmap_surface(object.pattern_bitmap, &surface)) {
            return false;
        }

        bool mono = is_mono(&copy.bitmap);

        brush_out->patterned = true;
        brush_out->color = dc->background_color;
        for (uint32_t y = 0; y < GFX_PATTERN_SIZE; y++) {
            for (uint32_t x = 0; x < GFX_PATTERN_SIZE; x++) {
                GfxColor cell = gfx_surface_read(&surface, x % surface.width, y % surface.height);

                if (mono) {
                    cell = gfx_mono_is_white(cell) ? dc->background_color : dc->text_color;
                }
                brush_out->cells[y * GFX_PATTERN_SIZE + x] = cell;
            }
        }
    } else if (gdi32_holds_mono(dc)) {
        /* A solid brush is laid as Windows 95 realizes it on a monochrome bitmap. */
        gfx_brush_dithered(brush_out, color);
    } else {
        gfx_brush_solid(brush_out, color);
    }

    brush_out->origin_x = object.realized ? object.origin_x : dc->origin_x + dc->brush_origin_x;
    brush_out->origin_y = object.realized ? object.origin_y : dc->origin_y + dc->brush_origin_y;

    return true;
}

/* ---- blits ------------------------------------------------------------------- */

/*
 * Where a blit lands: the DC's surface, what of it can be reached, and
 * whether it keeps only black and white.
 */
typedef struct Target
{
    GuiDc *dc;
    GfxSurface surface;
    GuiRegion visible;
    bool mono;
    /* A DIB section's, which takes colours to black and white by other rules (Q100MONO). */
    bool section;
    bool bracketed;
} Target;

/* Where a blit's pixels come from: a surface in device coordinates. */
typedef struct Origin
{
    GfxSurface surface;
    bool screen;
    bool mono;
    GfxColor key;
    /* A DIB of SetDIBitsToDevice's or StretchDIBits', which has no DC and so no key. */
    bool dib;
} Origin;

/*
 * How a colour source turns black and white in a monochrome destination
 * (Q100MONO): a DIB, which has no DC, by its colour, weighted into a bitmap
 * of the device's and summed into a DIB section; a DC's pixels by its
 * background colour into a bitmap of the device's, as BitBlt documents, and
 * by their colour into a DIB section.
 */
static gfx_mono_rule_t mono_rule(const Origin *from, const Target *target)
{
    if (from != NULL && from->dib) {
        return target->section ? GfxMonoSum : GfxMonoWeighted;
    }

    return target->section ? GfxMonoWeighted : GfxMonoKey;
}

static bool target_open(GuiDc *dc, RECT area, Target *out)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiGdiObject object;

    user32_dc_drawing(dc, area);
    if (surface == NULL || !user32_dc_visible(dc, area, &out->visible)) {
        return false;
    }
    out->dc = dc;
    out->surface = *surface;
    out->mono = dc->memory && bitmap_info(dc->bitmap, &object) && is_mono(&object.bitmap);
    out->section = out->mono && object.bitmap.section;
    out->bracketed = false;

    return true;
}

static bool origin_open(const GuiDc *dc, Origin *out)
{
    GuiGdiObject object;

    out->key = dc->background_color;
    out->dib = false;
    if (!dc->memory) {
        GfxSurface *surface = user32_surface();

        if (surface == NULL) {
            return false;
        }
        out->surface = *surface;
        out->screen = true;
        out->mono = false;
        return true;
    }

    out->screen = false;
    out->mono = bitmap_info(dc->bitmap, &object) && is_mono(&object.bitmap);
    user32_bitmap_pull(dc->bitmap);

    return user32_bitmap_surface(dc->bitmap, &out->surface);
}

/*
 * The cursor and carets come off the screen where the blit writes or reads
 * it, once for both: the bracket only counts its outermost use.
 */
static void bracket_begin(Target *target, const RECT *source_area)
{
    bool screen_target = !target->dc->memory;

    if (!screen_target && source_area == NULL) {
        user32_bitmap_pull(target->dc->bitmap);
        return;
    }

    if (screen_target && source_area != NULL) {
        user32_draw_begin_from(&target->visible, *source_area);
    } else if (screen_target) {
        user32_draw_begin(&target->visible);
    } else {
        GuiRegion region;

        gui_region_init(&region, *source_area);
        user32_bitmap_pull(target->dc->bitmap);
        user32_read_begin(&region);
    }
    target->bracketed = true;
}

static void bracket_end(Target *target)
{
    if (target->bracketed) {
        user32_draw_end();
    }
    if (target->dc->memory) {
        RECT bounds = gui_region_bounds(&target->visible);

        user32_bitmap_settle(target->dc->bitmap,
                             gfx_rect(bounds.left, bounds.top, bounds.right, bounds.bottom));
    }
}

static GfxRect gfx_of(RECT rect)
{
    return gfx_rect(rect.left, rect.top, rect.right, rect.bottom);
}

static RECT rect_of(GfxRect rect)
{
    RECT out = {rect.left, rect.top, rect.right, rect.bottom};

    return out;
}

/* A rectangle from a corner and two extents of either sign, as PatBlt takes it. */
static GfxRect normalized(int32_t x, int32_t y, int32_t width, int32_t height)
{
    int32_t left = width < 0 ? x + width : x;
    int32_t top = height < 0 ? y + height : y;

    return gfx_rect(left, top, left + (width < 0 ? -width : width),
                    top + (height < 0 ? -height : height));
}

/* What a stretch's destination covers: x + width + 1 to x for a negative width (Q34BMP mirror). */
static GfxRect stretch_cover(int32_t x, int32_t y, int32_t width, int32_t height)
{
    int32_t left = width < 0 ? x + width + 1 : x;
    int32_t top = height < 0 ? y + height + 1 : y;

    return gfx_rect(left, top, left + (width < 0 ? -width : width),
                    top + (height < 0 ? -height : height));
}

static uint8_t rop_index(DWORD rop)
{
    return (uint8_t) (rop >> 16);
}

static bool overlap(GfxRect one, GfxRect other)
{
    return one.left < other.right && other.left < one.right && one.top < other.bottom &&
           other.top < one.bottom;
}

/*
 * What a drawing reads of its own surface, copied aside before it writes any:
 * @p x and @p y, a place in the source, become the same place in the copy.
 * The copy holds only what the surface does, so that what a source partly off
 * it lacks stays lacking. False with no memory for it, or nothing to copy.
 */
static bool set_aside(const Origin *source, GfxRect read, int32_t *x, int32_t *y, Origin *copy_out,
                      PhysRange *range_out)
{
    GfxRect held = gfx_rect_intersect(read, gfx_surface_bounds(&source->surface));
    GfxSurface aside;

    if (gfx_rect_is_empty(held) ||
        !user32_scratch((uint32_t) (held.right - held.left), (uint32_t) (held.bottom - held.top),
                        range_out, &aside)) {
        return false;
    }

    GfxSource raw = {&source->surface, false, 0, 0, 0};
    GfxBlt save = {&aside,
                   false,
                   gfx_surface_bounds(&aside),
                   gfx_surface_bounds(&aside),
                   &raw,
                   held.left,
                   held.top,
                   NULL,
                   0xCC};

    gfx_blt(&save);
    *copy_out = *source;
    copy_out->surface = aside;
    *x -= held.left;
    *y -= held.top;

    return true;
}

/*
 * One BitBlt, PatBlt or SetDIBitsToDevice: @p source is NULL for an
 * operation that reads none. On one surface the source is copied aside
 * first when the destination is in pieces, so no piece reads what another
 * wrote.
 */
static void blit(GuiDc *dc, GfxRect rect, const Origin *source, int32_t source_x, int32_t source_y,
                 DWORD rop, const GfxBrush *pattern)
{
    Target target;
    GfxBrush brush;
    uint8_t index = rop_index(rop);
    bool has_brush = false;

    if (gfx_rop3_uses_pattern(index) && pattern != NULL) {
        brush = *pattern;
        has_brush = true;
    } else if (gfx_rop3_uses_pattern(index)) {
        has_brush = gdi32_brush(dc, dc->brush, &brush);
    }
    bool reads = gfx_rop3_uses_source(index) && source != NULL;
    PhysRange scratch_range;
    bool scratch = false;
    Origin copy;

    if (gfx_rop3_uses_pattern(index) && !has_brush) {
        return;
    }
    if (!target_open(dc, rect_of(rect), &target)) {
        return;
    }

    RECT source_area = {source_x, source_y, source_x + (rect.right - rect.left),
                        source_y + (rect.bottom - rect.top)};

    bracket_begin(&target, reads && source->screen ? &source_area : NULL);

    const Origin *from = reads ? source : NULL;

    if (reads && source->surface.pixels == target.surface.pixels &&
        (target.visible.count > 1 || user32_dc_clip_count(dc) > 1)) {
        scratch =
            set_aside(source, gfx_of(source_area), &source_x, &source_y, &copy, &scratch_range);
        from = scratch ? &copy : source;
    }

    GfxSource source_rules = {from != NULL ? &from->surface : NULL,
                              from != NULL && from->mono,
                              dc->text_color,
                              dc->background_color,
                              from != NULL ? from->key : 0,
                              mono_rule(from, &target)};

    User32Parts parts;
    const GuiRegion *part;

    user32_parts_begin(&parts, dc, &target.visible);
    irq_window_enter();
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t piece = 0; piece < part->count; piece++) {
            GfxBlt one = {&target.surface,
                          target.mono,
                          rect,
                          gfx_of(part->rects[piece]),
                          from != NULL ? &source_rules : NULL,
                          source_x - rect.left,
                          source_y - rect.top,
                          has_brush ? &brush : NULL,
                          index};

            gfx_blt(&one);
        }
    }
    irq_window_leave();

    bracket_end(&target);
    if (scratch) {
        user32_scratch_release(scratch_range);
    }
}

/*
 * One StretchBlt or StretchDIBits, in the destination DC's stretching mode.
 * A source on the destination's own surface, under it, is read whole first,
 * as Windows reads it: stretched or mirrored in place, as Paint flips its
 * picture, it would otherwise read pixels it has already written.
 */
static void stretch(GuiDc *dc, int32_t x, int32_t y, int32_t width, int32_t height,
                    const Origin *source, int32_t source_x, int32_t source_y, int32_t source_width,
                    int32_t source_height, DWORD rop)
{
    Target target;
    GfxBrush brush;
    uint8_t index = rop_index(rop);
    bool has_brush = gfx_rop3_uses_pattern(index) && gdi32_brush(dc, dc->brush, &brush);
    bool reads = gfx_rop3_uses_source(index) && source != NULL;
    GfxRect cover = stretch_cover(x, y, width, height);
    GfxRect read = stretch_cover(source_x, source_y, source_width, source_height);
    PhysRange scratch_range;
    bool scratch = false;
    Origin copy;

    if ((gfx_rop3_uses_pattern(index) && !has_brush) || width == 0 || height == 0) {
        return;
    }
    if (!target_open(dc, rect_of(cover), &target)) {
        return;
    }

    RECT source_area = rect_of(read);

    bracket_begin(&target, reads && source->screen ? &source_area : NULL);

    const Origin *from = reads ? source : NULL;

    if (reads && source->surface.pixels == target.surface.pixels && overlap(read, cover)) {
        scratch = set_aside(source, read, &source_x, &source_y, &copy, &scratch_range);
        from = scratch ? &copy : source;
    }

    GfxSource source_rules = {from != NULL ? &from->surface : NULL,
                              from != NULL && from->mono,
                              dc->text_color,
                              dc->background_color,
                              from != NULL ? from->key : 0,
                              mono_rule(from, &target)};

    User32Parts parts;
    const GuiRegion *part;

    user32_parts_begin(&parts, dc, &target.visible);
    irq_window_enter();
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t piece = 0; piece < part->count; piece++) {
            GfxStretch one = {&target.surface,
                              target.mono,
                              x,
                              y,
                              width,
                              height,
                              gfx_of(part->rects[piece]),
                              reads ? &source_rules : NULL,
                              source_x,
                              source_y,
                              source_width,
                              source_height,
                              has_brush ? &brush : NULL,
                              index,
                              dc->stretch_mode};

            gfx_stretch(&one);
        }
    }
    irq_window_leave();

    bracket_end(&target);
    if (scratch) {
        user32_scratch_release(scratch_range);
    }
}

/* A copy's place on one of its two sides: a corner and two extents of either sign. */
typedef struct Area
{
    int32_t x;
    int32_t y;
    int32_t width;
    int32_t height;
} Area;

/* A logical area on the surface the DC draws on. */
static Area area_of(const GuiDc *dc, Area logical)
{
    Area area = {gui_dc_screen_x(dc, logical.x), gui_dc_screen_y(dc, logical.y),
                 gui_dc_device_width(dc, logical.x, logical.width),
                 gui_dc_device_height(dc, logical.y, logical.height)};

    return area;
}

/* A DC's source side: its device's pixels, and the area of them that is read. */
static bool source_of(const GuiCall *call, DWORD hdc, Area logical, Origin *out, Area *area_out)
{
    const GuiDc *dc = gdi32_own_dc(call, hdc);

    if (dc == NULL || !origin_open(dc, out)) {
        return false;
    }
    *area_out = area_of(dc, logical);

    return true;
}

BOOL WINAPI g32_BitBlt(DWORD hdcDest, LONG nXDest, LONG nYDest, LONG nWidth, LONG nHeight,
                       DWORD hdcSrc, LONG nXSrc, LONG nYSrc, DWORD dwRop)
{
    GuiCall call;
    BOOL done = FALSE;
    const Gdi32Blt recorded = {nXDest, nYDest, nWidth,  nHeight, hdcSrc, nXSrc,
                               nYSrc,  nWidth, nHeight, dwRop,   false};

    if (gdi32_metafile_blt(hdcDest, &recorded, &done)) {
        return done;
    }

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdcDest);
    bool reads = gfx_rop3_uses_source(rop_index(dwRop));
    Origin source;
    Area from = {0, 0, 0, 0};

    if (dc != NULL && (!reads || source_of(&call, hdcSrc, (Area) {nXSrc, nYSrc, nWidth, nHeight},
                                           &source, &from))) {
        Area to = area_of(dc, (Area) {nXDest, nYDest, nWidth, nHeight});

        if (reads && (from.width != to.width || from.height != to.height)) {
            /* Two mappings that differ make it a stretch (Q119MDR bitblt). */
            stretch(dc, to.x, to.y, to.width, to.height, &source, from.x, from.y, from.width,
                    from.height, dwRop);
        } else {
            /* A negative extent moves the source corner with the destination's (PROVISIONAL). */
            blit(dc, normalized(to.x, to.y, to.width, to.height), reads ? &source : NULL,
                 from.x + (to.width < 0 ? to.width : 0), from.y + (to.height < 0 ? to.height : 0),
                 dwRop, NULL);
        }
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_StretchBlt(DWORD hdcDest, LONG nXOriginDest, LONG nYOriginDest, LONG nWidthDest,
                           LONG nHeightDest, DWORD hdcSrc, LONG nXOriginSrc, LONG nYOriginSrc,
                           LONG nWidthSrc, LONG nHeightSrc, DWORD dwRop)
{
    GuiCall call;
    BOOL done = FALSE;
    const Gdi32Blt recorded = {nXOriginDest, nYOriginDest, nWidthDest,  nHeightDest,
                               hdcSrc,       nXOriginSrc,  nYOriginSrc, nWidthSrc,
                               nHeightSrc,   dwRop,        true};

    if (gdi32_metafile_blt(hdcDest, &recorded, &done)) {
        return done;
    }

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdcDest);
    bool reads = gfx_rop3_uses_source(rop_index(dwRop));
    Origin source;
    Area from = {0, 0, nWidthSrc, nHeightSrc};

    if (dc != NULL && (!reads || source_of(&call, hdcSrc,
                                           (Area) {nXOriginSrc, nYOriginSrc, nWidthSrc, nHeightSrc},
                                           &source, &from))) {
        Area to = area_of(dc, (Area) {nXOriginDest, nYOriginDest, nWidthDest, nHeightDest});

        stretch(dc, to.x, to.y, to.width, to.height, reads ? &source : NULL, from.x, from.y,
                from.width, from.height, dwRop);
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

/* A negative extent covers x + width up to x (Q34BMP ops: PatBlt(2, 6, -2, -2)). */
BOOL WINAPI g32_PatBlt(DWORD hdc, LONG nXLeft, LONG nYLeft, LONG nWidth, LONG nHeight, DWORD dwRop)
{
    GuiCall call;
    BOOL done = FALSE;
    const uint32_t recorded[] = {dwRop & 0xFFFFU,   dwRop >> 16,       (uint32_t) nHeight,
                                 (uint32_t) nWidth, (uint32_t) nYLeft, (uint32_t) nXLeft};

    if (gdi32_metafile_record(hdc, META_PATBLT, recorded, 6, &done)) {
        return done;
    }

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !gfx_rop3_uses_source(rop_index(dwRop))) {
        Area area = area_of(dc, (Area) {nXLeft, nYLeft, nWidth, nHeight});

        blit(dc, normalized(area.x, area.y, area.width, area.height), NULL, 0, 0, dwRop, NULL);
        done = TRUE;
    }

    gui_gateway_leave(&call);

    return done;
}

/*
 * As a pattern brush made from a monochrome 8x8 bitmap is laid in a DC whose
 * colours are the defaults: its 0 bits black, its 1 bits white, from the
 * DC's origin (Q34BMP mpat).
 */
void gdi32_pattern_blit(GuiDc *dc, RECT area, const uint8_t rows[GFX_PATTERN_SIZE], uint32_t rop)
{
    GfxBrush brush;

    gfx_brush_bits(&brush, rows, GFX_RGB(0xFF, 0xFF, 0xFF), GFX_RGB(0, 0, 0));
    brush.origin_x = dc->origin_x;
    brush.origin_y = dc->origin_y;
    blit(dc, gfx_of(area), NULL, 0, 0, rop, &brush);
}

void gdi32_fill_with_brush(GuiDc *dc, RECT area, uint32_t brush)
{
    uint32_t selected = dc->brush;

    dc->brush = brush;
    blit(dc, gfx_of(area), NULL, 0, 0, 0x00F00021U, NULL);
    dc->brush = selected;
}

LONG WINAPI g32_SetStretchBltMode(DWORD hdc, LONG iStretchMode)
{
    const uint32_t mode[] = {(uint32_t) iStretchMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETSTRETCHBLTMODE, mode, 1, &recorded)) {
        return recorded;
    }

    GuiCall call;
    LONG previous = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && iStretchMode >= (LONG) GFX_STRETCH_ANDSCANS &&
        iStretchMode <= (LONG) GFX_STRETCH_HALFTONE) {
        previous = (LONG) dc->stretch_mode;
        dc->stretch_mode = (uint32_t) iStretchMode;
    }

    gui_gateway_leave(&call);

    return previous;
}

LONG WINAPI g32_GetStretchBltMode(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    LONG mode = dc != NULL ? (LONG) dc->stretch_mode : 0;

    gui_gateway_leave(&call);

    return mode;
}

/*
 * The colour the pixel was given, as the bitmap keeps it; -1 where nothing can
 * be set, and 1 in a metafile (Q121MFR).
 */
DWORD WINAPI g32_SetPixel(DWORD hdc, LONG X, LONG Y, DWORD crColor)
{
    const uint32_t pixel[] = {crColor, crColor >> 16, (uint32_t) Y, (uint32_t) X};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETPIXEL, pixel, 4, &recorded)) {
        return (DWORD) recorded;
    }

    GuiCall call;
    DWORD set = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = dc != NULL ? user32_dc_surface(dc) : NULL;

    if (surface != NULL) {
        int32_t x = gui_dc_screen_x(dc, X);
        int32_t y = gui_dc_screen_y(dc, Y);
        RECT point = {x, y, x + 1, y + 1};
        GuiRegion visible;

        user32_dc_drawing(dc, point);
        if (user32_dc_visible(dc, point, &visible) && visible.count != 0 &&
            user32_dc_clip_holds(dc, x, y)) {
            user32_dc_begin(dc, &visible);
            gfx_surface_row(surface, (uint32_t) y)[x] =
                gfx_surface_pack(surface, gdi32_dc_color(dc, crColor));
            user32_dc_end(dc, &visible, point);
            set = gdi32_colorref(gfx_surface_read(surface, (uint32_t) x, (uint32_t) y));
        }
    }

    gui_gateway_leave(&call);

    return set;
}

/* TRUE where SetPixel sets a pixel, and FALSE where nothing can be set (Q119GDI setv). */
BOOL WINAPI g32_SetPixelV(DWORD hdc, LONG X, LONG Y, DWORD crColor)
{
    return g32_SetPixel(hdc, X, Y, crColor) != CLR_INVALID ? TRUE : FALSE;
}

/* ---- memory DCs and bitmaps ------------------------------------------------------- */

DWORD WINAPI g32_CreateCompatibleDC(DWORD hdc)
{
    GuiCall call;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (hdc == 0 || gdi32_own_dc(&call, hdc) != NULL) {
        GuiDc *dc = gui_dc_create_memory(&user32_desktop()->dcs, call.context.pid);

        made = dc != NULL ? dc->hdc : 0;
    }

    gui_gateway_leave(&call);

    return made;
}

/*
 * An information context of the display: a DC of the screen to ask about,
 * GetDeviceCaps and GetObjectType answering as for the screen's, with
 * nothing to draw on (Q53GAME ic, iccap, icdraw). Any driver name is the
 * display's (PROVISIONAL: Q53GAME asked for "DISPLAY" only; asking for a
 * printer was left out of the probe).
 */
DWORD WINAPI g32_CreateICA(const char *lpszDriver, const char *lpszDevice, const char *lpszOutput,
                           const void *lpdvmInit)
{
    GuiCall call;
    DWORD made = 0;

    (void) lpszDriver;
    (void) lpszDevice;
    (void) lpszOutput;
    (void) lpdvmInit;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gui_dc_create_memory(&user32_desktop()->dcs, call.context.pid);

    if (dc != NULL) {
        RECT nothing = {0, 0, 0, 0};

        dc->memory = false;
        dc->information = true;
        dc->clip = nothing;
        made = dc->hdc;
    }

    gui_gateway_leave(&call);

    return made;
}

/*
 * Where a DC's (0, 0) is on the screen: a window's corner or its client's,
 * the screen's own 0, 0, and 0, 0 for a memory DC or an information context;
 * the viewport origin plays no part (Q53GAME dcorg).
 */
BOOL WINAPI g32_GetDCOrgEx(DWORD hdc, POINT *lpPoint)
{
    GuiCall call;
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        POINT origin = {0, 0};

        if (!dc->memory && !dc->information) {
            origin.x = dc->origin_x;
            origin.y = dc->origin_y;
        }
        answered = process_copy_out(lpPoint, &origin, sizeof(origin)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

/* A memory DC goes, and its bitmap is selected nowhere any more; so does an
   information context, and a display's DC CreateDCA made; any other DC stays. */
BOOL gdi32_delete_memory_dc(const GuiCall *call, DWORD hdc)
{
    const GuiDc *dc = gdi32_own_dc(call, hdc);

    return dc != NULL && (dc->memory || dc->information || dc->created) &&
                   gui_dc_free(&user32_desktop()->dcs, hdc)
               ? TRUE
               : FALSE;
}

/* What a bitmap of @p width by @p height made for the screen or a DC is. */
static void device_info(GuiGdiBitmapInfo *info, uint32_t width, uint32_t height, bool mono)
{
    memset(info, 0, sizeof(*info));
    info->width = width;
    info->height = height;
    info->planes = 1;
    info->bits = mono ? 1U : SCREEN_BITS_PER_PIXEL;
    info->type = mono ? 0U : GUI_BITMAP_TYPE_DEVICE;
}

/*
 * A DIB section of @p like's format, rows, depth, colour table and masks,
 * its bits zero in the caller's memory: what a bitmap compatible with a
 * memory DC holding a section is (COMCTL32's image lists grow their strips
 * so, and read them through bmBits: Q49CCB ilbm). The rows' order and the
 * masks are PROVISIONAL: no probe reads them back.
 */
static DWORD section_like(const GuiCall *call, uint32_t like, const GuiGdiBitmapInfo *format,
                          uint32_t width, uint32_t height)
{
    uint32_t stride = gfx_dib_stride(width, format->section_bpp);
    uint32_t address = 0;

    if (stride > DIB_ROW_MAX || !user32_bitmap_section_memory(stride * height, &address)) {
        return 0;
    }

    GuiGdiBitmapInfo info;

    memset(&info, 0, sizeof(info));
    info.width = width;
    info.height = height;
    info.planes = 1;
    info.bits = format->section_bpp;
    info.section = true;
    info.section_bits = address;
    info.section_height = format->section_height < 0 ? -(int32_t) height : (int32_t) height;
    info.section_bpp = format->section_bpp;
    info.section_colors = format->section_colors;
    info.section_fields = format->section_fields;

    DWORD made = user32_bitmap_create(call->context.pid, &info);
    const GfxColor *from = user32_bitmap_table(like);
    GfxColor *table = made != 0 ? user32_bitmap_table(made) : NULL;

    for (uint32_t index = 0; table != NULL && from != NULL && index < info.section_colors;
         index++) {
        table[index] = from[index];
    }
    if (made == 0) {
        address_space_release(process_address_space(), address);
    }

    return made;
}

/*
 * Compatible with the screen: the screen's depth; with a memory DC: its
 * bitmap's, which is monochrome until something else is selected (Q34BMP
 * cc_mem), and a DIB section of the same format when one is selected. A
 * zero size is the 1x1 default bitmap; a negative one nothing.
 */
DWORD WINAPI g32_CreateCompatibleBitmap(DWORD hdc, LONG nWidth, LONG nHeight)
{
    GuiCall call;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && nWidth >= 0 && nHeight >= 0 && nWidth <= BITMAP_WIDTH_MAX &&
        nHeight <= BITMAP_HEIGHT_MAX) {
        GuiGdiObject selected;
        GuiGdiBitmapInfo info;
        bool held = dc->memory && bitmap_info(dc->bitmap, &selected);
        bool mono = held && is_mono(&selected.bitmap);

        if (nWidth == 0 || nHeight == 0) {
            made = GUI_DEFAULT_BITMAP;
        } else if (held && selected.bitmap.section) {
            made = section_like(&call, dc->bitmap, &selected.bitmap, (uint32_t) nWidth,
                                (uint32_t) nHeight);
        } else {
            device_info(&info, (uint32_t) nWidth, (uint32_t) nHeight, mono);
            made = user32_bitmap_create(call.context.pid, &info);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* Windows 95 discards none: it makes a compatible one. */
DWORD WINAPI g32_CreateDiscardableBitmap(DWORD hdc, LONG nWidth, LONG nHeight)
{
    return g32_CreateCompatibleBitmap(hdc, nWidth, nHeight);
}

/* Rows of a DDB, WORD-aligned and top row first, written over its pixels. */
static void ddb_store(uint32_t handle, const GuiGdiBitmapInfo *info, const uint8_t *bits,
                      uint32_t stride, uint32_t bytes)
{
    GfxColor table[GFX_DIB_TABLE_MAX];
    GfxRowFormat format = ddb_format(info, table);
    GfxSurface surface;
    uint32_t own_stride = gfx_ddb_stride(info->width, depth_of(info));

    if (!user32_bitmap_surface(handle, &surface) || own_stride > DIB_ROW_MAX) {
        return;
    }
    for (uint32_t y = 0; y < info->height && y * stride < bytes; y++) {
        uint32_t take = bytes - y * stride < own_stride ? bytes - y * stride : own_stride;
        /* A partial last row keeps the pixels its bytes do not reach. */
        uint32_t whole = take * 8U / depth_of(info);

        if (!process_copy_in(row, bits + y * stride, take)) {
            return;
        }
        gfx_row_read_run(row, 0, whole < info->width ? whole : info->width, &format,
                         gfx_surface_row(&surface, y));
    }
    user32_bitmap_settle(handle, gfx_surface_bounds(&surface));
}

static DWORD create_bitmap(const GuiCall *call, LONG width, LONG height, DWORD planes, DWORD bits,
                           const void *initial, uint32_t stride)
{
    GuiGdiBitmapInfo info;

    if (width < 0 || height < 0 || width > BITMAP_WIDTH_MAX || height > BITMAP_HEIGHT_MAX ||
        planes == 0 || !DIB_DEPTHS_OK(planes * bits)) {
        return 0;
    }
    if (width == 0 || height == 0) {
        return GUI_DEFAULT_BITMAP;
    }

    memset(&info, 0, sizeof(info));
    info.width = (uint32_t) width;
    info.height = (uint32_t) height;
    info.planes = planes;
    info.bits = bits;

    DWORD handle = user32_bitmap_create(call->context.pid, &info);

    /* A bitmap of several planes takes no initial bits here (PROVISIONAL). */
    if (handle != 0 && initial != NULL && planes == 1U) {
        ddb_store(handle, &info, initial, stride, stride * info.height);
    }

    return handle;
}

/*
 * Any depth a DIB can have, with bmType 0 whatever it is (Q34BMP cb_*); a
 * zero size is the 1x1 default bitmap. Initial bits are rows rounded to a
 * WORD, top row first.
 */
DWORD WINAPI g32_CreateBitmap(LONG nWidth, LONG nHeight, DWORD cPlanes, DWORD cBitsPerPel,
                              const void *lpvBits)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD made = create_bitmap(&call, nWidth, nHeight, cPlanes, cBitsPerPel, lpvBits,
                               nWidth > 0 ? gfx_ddb_stride((uint32_t) nWidth, cBitsPerPel) : 0);

    gui_gateway_leave(&call);

    return made;
}

/* A bitmap's dimension given in @p old_out, and @p set, unless that is NULL, in its place. */
static BOOL bitmap_dimension(DWORD bitmap, const SIZE *set, SIZE *old_out)
{
    GuiCall call;
    BOOL found = FALSE;
    SIZE old = {0, 0};

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiGdiObject *object = gui_gdi_get(&user32_desktop()->gdi, bitmap);

    if (object != NULL && object->kind == GuiGdiBitmap) {
        old = (SIZE) {object->bitmap.dimension_width, object->bitmap.dimension_height};
        if (set != NULL) {
            object->bitmap.dimension_width = (int16_t) set->cx;
            object->bitmap.dimension_height = (int16_t) set->cy;
        }
        found = old_out == NULL || process_copy_out(old_out, &old, sizeof(old));
    }

    gui_gateway_leave(&call);

    return found;
}

/*
 * 0 by 0 until it is set. A handle of no bitmap leaves the SIZE as it was, where
 * Windows 95 writes into it (Q119GDI dim).
 */
BOOL WINAPI g32_GetBitmapDimensionEx(DWORD hBitmap, SIZE *lpDimension)
{
    return lpDimension != NULL ? bitmap_dimension(hBitmap, NULL, lpDimension) : FALSE;
}

/* Kept in 16 bits, as Windows 95's GDI keeps everything (Q119GDI dim large). */
BOOL WINAPI g32_SetBitmapDimensionEx(DWORD hBitmap, LONG nWidth, LONG nHeight, SIZE *lpSize)
{
    SIZE set = {nWidth, nHeight};

    return bitmap_dimension(hBitmap, &set, lpSize);
}

/* The program's bmWidthBytes is how its bits are laid out (Q34BMP indirect). */
DWORD WINAPI g32_CreateBitmapIndirect(const BITMAP *lpbm)
{
    GuiCall call;
    BITMAP shape;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (process_copy_in(&shape, lpbm, sizeof(shape)) && shape.bmWidthBytes >= 0) {
        made =
            create_bitmap(&call, shape.bmWidth, shape.bmHeight, shape.bmPlanes, shape.bmBitsPixel,
                          (const void *) (uintptr_t) shape.bmBits, (uint32_t) shape.bmWidthBytes);
    }

    gui_gateway_leave(&call);

    return made;
}

static uint32_t section_from(uint32_t pid, const void *header, uint32_t usage, DWORD palette,
                             uint32_t *address_out, uint32_t *size_out)
{
    uint32_t address = 0;
    GuiGdiBitmapInfo info;

    if (!dib_read(header, usage, palette, &dib) || dib.compression != BI_RGB ||
        !user32_bitmap_section_memory(dib.stride * dib.height, &address)) {
        return 0;
    }
    memset(&info, 0, sizeof(info));
    info.width = dib.width;
    info.height = dib.height;
    info.planes = 1;
    info.bits = dib.bits;
    info.section = true;
    info.section_bits = address;
    info.section_height = dib.top_down ? -(int32_t) dib.height : (int32_t) dib.height;
    info.section_bpp = dib.bits;
    info.section_colors = dib.colors;
    info.section_fields = dib.fields;

    uint32_t made = user32_bitmap_create(pid, &info);
    GfxColor *table = made != 0 ? user32_bitmap_table(made) : NULL;

    for (uint32_t index = 0; table != NULL && index < dib.colors; index++) {
        table[index] = dib.table[index];
    }
    if (made == 0) {
        address_space_release(process_address_space(), address);
        return 0;
    }
    *address_out = address;
    *size_out = dib.stride * dib.height;

    return made;
}

uint32_t gdi32_section_from_dib(uint32_t pid, const void *header, const void *pixels)
{
    uint32_t to;
    uint32_t size;

    /* A packed one has no bytes a section could hold (PROVISIONAL). */
    if (dib_read(header, DIB_RGB_COLORS, 0, &dib) && dib.compression != BI_RGB) {
        return gdi32_bitmap_from_dib(pid, header, pixels);
    }

    uint32_t made = section_from(pid, header, DIB_RGB_COLORS, 0, &to, &size);
    const uint8_t *from = pixels != NULL ? pixels : (const uint8_t *) header + dib.header_bytes;

    /* By way of a row's buffer; bits cut short leave the rest as it was made, zero. */
    for (uint32_t at = 0; made != 0 && at < size; at += DIB_ROW_MAX) {
        uint32_t count = size - at < DIB_ROW_MAX ? size - at : DIB_ROW_MAX;

        if (!process_copy_in(row, from + at, count) ||
            !process_copy_out((void *) (uintptr_t) (to + at), row, count)) {
            break;
        }
    }

    return made;
}

/*
 * The bits are in the caller's memory and the bitmap reads them at each
 * use; a file mapping is not offered (PROVISIONAL).
 */
DWORD WINAPI g32_CreateDIBSection(DWORD hdc, const void *pbmi, DWORD iUsage, DWORD *ppvBits,
                                  DWORD hSection, DWORD dwOffset)
{
    GuiCall call;
    DWORD made = 0;
    uint32_t address = 0;
    uint32_t size = 0;

    (void) dwOffset;
    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiDc *dc = hdc != 0 ? gdi32_own_dc(&call, hdc) : NULL;

    if ((hdc == 0 || dc != NULL) && hSection == 0) {
        made = section_from(call.context.pid, pbmi, iUsage, dc != NULL ? dc->palette : 0, &address,
                            &size);
        /* The handle names the section even where the pointer cannot be given. */
        if (made != 0 && ppvBits != NULL) {
            (void) process_copy_out(ppvBits, &address, sizeof(address));
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/*
 * The bitmap's own rows, WORD-aligned: at most its size is copied, and the
 * answer is how much was (Q34BMP bits: 8 bytes of a 16x4 mono bitmap).
 */
LONG WINAPI g32_GetBitmapBits(DWORD hbmp, LONG cbBuffer, void *lpvBits)
{
    GuiCall call;
    GuiGdiObject object;
    GfxSurface surface;
    LONG copied = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (cbBuffer > 0 && bitmap_info(hbmp, &object) && user32_bitmap_surface(hbmp, &surface)) {
        GfxColor table[GFX_DIB_TABLE_MAX];
        GfxRowFormat format = ddb_format(&object.bitmap, table);
        uint32_t stride = gfx_ddb_stride(object.bitmap.width, depth_of(&object.bitmap));

        user32_bitmap_pull(hbmp);
        gfx_found_forget(&found);
        for (uint32_t y = 0; y < object.bitmap.height && stride <= DIB_ROW_MAX; y++) {
            uint32_t left = (uint32_t) cbBuffer - (uint32_t) copied;
            uint32_t take = stride < left ? stride : left;

            if (take == 0) {
                break;
            }
            memset(row, 0, stride);
            gfx_row_write_run(row, 0, object.bitmap.width, &format, gfx_surface_row(&surface, y),
                              &found);
            if (!process_copy_out((uint8_t *) lpvBits + copied, row, take)) {
                break;
            }
            copied += (LONG) take;
        }
    }

    gui_gateway_leave(&call);

    return copied;
}

/* Rows from the start, as many bytes as given up to the bitmap's size (Q34BMP setbits). */
LONG WINAPI g32_SetBitmapBits(DWORD hbmp, DWORD cBytes, const void *lpBits)
{
    GuiCall call;
    GuiGdiObject object;
    LONG set = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (bitmap_info(hbmp, &object) && lpBits != NULL) {
        uint32_t stride = gfx_ddb_stride(object.bitmap.width, depth_of(&object.bitmap));
        uint32_t size = stride * object.bitmap.height;
        uint32_t bytes = cBytes < size ? cBytes : size;

        user32_bitmap_pull(hbmp);
        ddb_store(hbmp, &object.bitmap, lpBits, stride, bytes);
        set = (LONG) bytes;
    }

    gui_gateway_leave(&call);

    return set;
}

/* ---- DIBs ---------------------------------------------------------------------- */

/* A DIB section's own colours, black for those that it was given none for (PROVISIONAL). */
static void own_table(uint32_t bitmap, const GuiGdiBitmapInfo *info, GfxColor *table,
                      uint32_t count)
{
    const GfxColor *kept = user32_bitmap_table(bitmap);

    for (uint32_t index = 0; index < count; index++) {
        table[index] = kept != NULL && index < info->section_colors ? kept[index] : 0;
    }
}

/* A DIB section's row, from the picture's top, as its owner's memory has it, into the row's room.
 */
static bool own_row(const GuiGdiBitmapInfo *info, uint32_t y, uint32_t stride)
{
    uint32_t line = info->section_height < 0 ? y : info->height - 1U - y;

    return process_copy_in(row, (const void *) (uintptr_t) (info->section_bits + line * stride),
                           stride);
}

/*
 * A bitmap's scans as a DIB at the depth asked for, bottom-up unless the
 * height is negative; at 8 bits and fewer the table is GetDIBits' own
 * (gfx_dib_default_table), and BI_BITFIELDS at 16 bits gets the 5-5-5 masks
 * whatever it gave, its pixels stored as BI_RGB's (Q52BMP2 get16f, g16f).
 * biSizeImage and biClrUsed are left as given (Q34BMP getdib), but with no
 * bits to fill biSizeImage is the size they would take (Q52BMP2 hdr8,
 * hdr24). With biBitCount 0 only the header is filled in, from the bitmap,
 * and the answer is its height (Q34BMP getdibh, PROVISIONAL). A DIB
 * section's colours go to 1 bit as a blit's do into a monochrome bitmap:
 * white only where they equal the DC's background colour (Paint's
 * monochrome save, SHOTSPA6: orange on white became black; PROVISIONAL:
 * one colour, on a white background, was measured).
 *
 * A DIB section asked for at its own depth gives its own colours and the
 * indexes that it holds, which is how OLE draws a picture of a few colours:
 * a Visual Basic program's of 2, 16 and 256 had each colour of its file on
 * Windows 95.
 */
LONG WINAPI g32_GetDIBits(DWORD hdc, DWORD hbmp, DWORD uStartScan, DWORD cScanLines, void *lpvBits,
                          void *lpbi, DWORD uUsage)
{
    GuiCall call;
    GuiGdiObject object;
    GfxSurface surface;
    BITMAPINFOHEADER header;
    LONG lines = 0;

    (void) uUsage;
    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && bitmap_info(hbmp, &object) && user32_bitmap_surface(hbmp, &surface) &&
        process_copy_in(&header, lpbi, sizeof(header)) && header.biSize >= sizeof(header)) {
        const GuiGdiBitmapInfo *info = &object.bitmap;

        user32_bitmap_pull(hbmp);
        if (header.biBitCount == 0) {
            header.biWidth = (LONG) info->width;
            header.biHeight = (LONG) info->height;
            header.biPlanes = 1;
            header.biBitCount = (WORD) depth_of(info);
            header.biCompression = BI_RGB;
            header.biSizeImage = gfx_dib_stride(info->width, depth_of(info)) * info->height;
            lines = process_copy_out(lpbi, &header, sizeof(header)) ? (LONG) info->height : 0;
        } else if (DIB_DEPTHS_OK(header.biBitCount)) {
            GfxColor table[GFX_DIB_TABLE_MAX];
            uint32_t bits = header.biBitCount;
            uint32_t count = gfx_dib_default_table(bits, table);
            GfxRowFormat format = {bits, table, count, GfxFieldsNone};
            uint32_t stride = gfx_dib_stride(info->width, bits);
            bool top_down = header.biHeight < 0;
            uint8_t *table_out = (uint8_t *) lpbi + header.biSize;
            bool ok = stride <= DIB_ROW_MAX;
            bool keyed = bits == 1U && info->section && depth_of(info) != 1U;
            bool own = bits <= 8U && info->section && depth_of(info) == bits;

            if (own) {
                own_table(hbmp, info, table, count);
            }
            if (header.biCompression == BI_BITFIELDS && bits == 16U) {
                static const uint32_t masks[3] = {0x7C00U, 0x03E0U, 0x001FU};

                ok = ok && process_copy_out(table_out, masks, sizeof(masks));
            }
            for (uint32_t index = 0; ok && index < count; index++) {
                uint8_t quad[4] = {(uint8_t) GFX_COLOR_BLUE(table[index]),
                                   (uint8_t) GFX_COLOR_GREEN(table[index]),
                                   (uint8_t) GFX_COLOR_RED(table[index]), 0};

                ok = process_copy_out(table_out + index * 4U, quad, sizeof(quad));
            }
            gfx_found_forget(&found);
            for (uint32_t scan = uStartScan;
                 ok && lpvBits != NULL && scan < uStartScan + cScanLines && scan < info->height;
                 scan++) {
                uint32_t y = top_down ? scan : info->height - 1U - scan;
                const GfxColor *colors = gfx_surface_row(&surface, y);

                memset(row, 0, stride);
                if (own) {
                    ok = own_row(info, y, stride);
                } else if (!keyed) {
                    gfx_row_write_run(row, 0, info->width, &format, colors, &found);
                }
                for (uint32_t x = 0; keyed && x < info->width; x++) {
                    if ((colors[x] & 0x00FFFFFFU) == (dc->background_color & 0x00FFFFFFU)) {
                        row[x / 8U] |= (uint8_t) (0x80U >> (x % 8U));
                    }
                }
                ok = ok && process_copy_out((uint8_t *) lpvBits + (scan - uStartScan) * stride, row,
                                            stride);
                lines += ok ? 1 : 0;
            }
            if (ok && lpvBits == NULL) {
                header.biSizeImage = stride * info->height;
                lines = process_copy_out(lpbi, &header, sizeof(header)) ? (LONG) info->height : 0;
            }
        }
    }

    gui_gateway_leave(&call);

    return lines;
}

/*
 * A DIB's scans written over a bitmap's rows, the DIB's own height deciding
 * where: a bottom-up 8x2 DIB lands on the top two rows of an 8x4 bitmap
 * (Q52BMP2 short). A DIB of another width than the bitmap's, or taller, is
 * refused with 0 and no change (Q34BMP setdib; Q52BMP2 narrow, wide, tall).
 */
LONG WINAPI g32_SetDIBits(DWORD hdc, DWORD hbmp, DWORD uStartScan, DWORD cScanLines,
                          const void *lpvBits, const void *lpbmi, DWORD fuColorUse)
{
    GuiCall call;
    GuiGdiObject object;
    GfxSurface surface;
    LONG lines = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiDc *dc = hdc != 0 ? gdi32_own_dc(&call, hdc) : NULL;

    if (bitmap_info(hbmp, &object) && user32_bitmap_surface(hbmp, &surface) &&
        dib_read(lpbmi, fuColorUse, dc != NULL ? dc->palette : 0, &dib) &&
        dib.width == object.bitmap.width && dib.height <= object.bitmap.height &&
        dib_unpack(&dib, lpvBits)) {
        const GuiGdiBitmapInfo *info = &object.bitmap;
        GfxRowFormat format = dib_format(&dib);
        uint32_t top = info->height;
        uint32_t bottom = 0;

        user32_bitmap_pull(hbmp);
        for (uint32_t scan = uStartScan; scan < uStartScan + cScanLines && scan < dib.height;
             scan++) {
            uint32_t y = dib_row_of(&dib, scan);

            if (!dib_scan(&dib, lpvBits, scan - uStartScan)) {
                break;
            }
            gfx_row_read_run(row, 0, info->width, &format, gfx_surface_row(&surface, y));
            top = y < top ? y : top;
            bottom = y + 1U > bottom ? y + 1U : bottom;
            lines++;
        }
        if (lines > 0) {
            user32_bitmap_settle(
                hbmp, gfx_rect(0, (int32_t) top, (int32_t) info->width, (int32_t) bottom));
        }
        dib_done();
    }

    gui_gateway_leave(&call);

    return lines;
}

/*
 * Where a source rectangle of a DIB lies, top row first: a bottom-up DIB's
 * y counts up from its bottom.
 */
static int32_t dib_top(const Dib *source, int32_t y, int32_t height)
{
    return source->top_down ? y : (int32_t) source->height - y - height;
}

/*
 * The DIB placed as it is, its scans first .. first + count - 1 only (Q34BMP
 * todev), pixel for pixel and upright however the DC is mapped (Q119MDR dib).
 */
LONG WINAPI g32_SetDIBitsToDevice(DWORD hdc, LONG XDest, LONG YDest, DWORD dwWidth, DWORD dwHeight,
                                  LONG XSrc, LONG YSrc, DWORD uStartScan, DWORD cScanLines,
                                  const void *lpvBits, const void *lpbmi, DWORD fuColorUse)
{
    GuiCall call;
    LONG lines = 0;
    PhysRange range;
    Origin source;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && dwWidth <= BITMAP_WIDTH_MAX && dwHeight <= BITMAP_HEIGHT_MAX &&
        dib_read(lpbmi, fuColorUse, dc->palette, &dib)) {
        int32_t top = dib_top(&dib, YSrc, (int32_t) dwHeight);
        uint32_t first_row = dib_row_of(&dib, uStartScan);
        uint32_t last_scan = uStartScan + cScanLines - 1U;
        uint32_t last_row = dib_row_of(&dib, last_scan < dib.height ? last_scan : dib.height - 1U);
        int32_t held_top = (int32_t) (first_row < last_row ? first_row : last_row);
        int32_t held_bottom = (int32_t) (first_row > last_row ? first_row : last_row) + 1;
        GfxRect rect = gfx_rect(gui_dc_screen_x(dc, XDest), gui_dc_screen_y(dc, YDest),
                                gui_dc_screen_x(dc, XDest) + (int32_t) dwWidth,
                                gui_dc_screen_y(dc, YDest) + (int32_t) dwHeight);

        /* Only the rows the bits hold are drawn. */
        if (top < held_top) {
            rect.top += held_top - top;
            top = held_top;
        }
        if (top + (rect.bottom - rect.top) > held_bottom) {
            rect.bottom = rect.top + (held_bottom - top);
        }

        GfxRect part = dib_part(&dib, gfx_rect(XSrc, top, XSrc + (rect.right - rect.left),
                                               top + (rect.bottom - rect.top)));

        source.screen = false;
        source.mono = false;
        source.key = 0;
        source.dib = true;
        lines = (LONG) cScanLines;
        if (cScanLines == 0 || gfx_rect_is_empty(part)) {
            /* Nothing of it to draw. */
        } else if (dib_surface(&dib, lpvBits, uStartScan, cScanLines, part, &range,
                               &source.surface)) {
            blit(dc, rect, &source, XSrc - part.left, top - part.top, 0x00CC0020U, NULL);
            user32_scratch_release(range);
        } else {
            lines = 0;
        }
    }

    gui_gateway_leave(&call);

    return lines;
}

/*
 * The DIB's source rectangle stretched in the DC's mode; a negative
 * destination width mirrors it (Q34BMP sdibmx). The answer is the source's
 * height (PROVISIONAL: Q34BMP drew whole DIBs only).
 */
LONG WINAPI g32_StretchDIBits(DWORD hdc, LONG XDest, LONG YDest, LONG nDestWidth, LONG nDestHeight,
                              LONG XSrc, LONG YSrc, LONG nSrcWidth, LONG nSrcHeight,
                              const void *lpBits, const void *lpBitsInfo, DWORD iUsage, DWORD dwRop)
{
    GuiCall call;
    LONG lines = 0;
    PhysRange range;
    Origin source;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && nSrcHeight >= 0 && nSrcWidth >= 0 &&
        dib_read(lpBitsInfo, iUsage, dc->palette, &dib)) {
        Area to = area_of(dc, (Area) {XDest, YDest, nDestWidth, nDestHeight});
        int32_t top = dib_top(&dib, YSrc, nSrcHeight);
        GfxRect part = dib_part(&dib, gfx_rect(XSrc, top, XSrc + nSrcWidth, top + nSrcHeight));

        source.screen = false;
        source.mono = false;
        source.key = 0;
        source.dib = true;
        lines = nSrcHeight;
        if (!gfx_rop3_uses_source(rop_index(dwRop))) {
            stretch(dc, to.x, to.y, to.width, to.height, NULL, 0, 0, 0, 0, dwRop);
        } else if (gfx_rect_is_empty(part)) {
            /* Nothing of it to draw. */
        } else if (dib_surface(&dib, lpBits, 0, dib.height, part, &range, &source.surface)) {
            stretch(dc, to.x, to.y, to.width, to.height, &source, XSrc - part.left, top - part.top,
                    nSrcWidth, nSrcHeight, dwRop);
            user32_scratch_release(range);
        } else {
            lines = 0;
        }
    }

    gui_gateway_leave(&call);

    return lines;
}

/* The colour table of the DIB section a memory DC of the caller's has selected, or NULL. */
static GfxColor *section_table(const GuiCall *call, DWORD hdc, uint32_t *colors_out)
{
    const GuiDc *dc = gdi32_own_dc(call, hdc);
    GuiGdiObject object;

    if (dc == NULL || !dc->memory || !bitmap_info(dc->bitmap, &object) || !object.bitmap.section) {
        return NULL;
    }
    *colors_out = object.bitmap.section_colors;

    return user32_bitmap_table(dc->bitmap);
}

/* The selected DIB section's own table, as RGBQUADs; 0 for anything else (Q34BMP dibpx). */
DWORD WINAPI g32_GetDIBColorTable(DWORD hdc, DWORD uStartIndex, DWORD cEntries, void *pColors)
{
    GuiCall call;
    DWORD copied = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    uint32_t colors = 0;
    const GfxColor *table = section_table(&call, hdc, &colors);

    for (uint32_t index = uStartIndex;
         table != NULL && index < colors && index < uStartIndex + cEntries; index++) {
        uint8_t quad[4] = {(uint8_t) GFX_COLOR_BLUE(table[index]),
                           (uint8_t) GFX_COLOR_GREEN(table[index]),
                           (uint8_t) GFX_COLOR_RED(table[index]), 0};

        if (!process_copy_out((uint8_t *) pColors + copied * 4U, quad, sizeof(quad))) {
            break;
        }
        copied++;
    }

    gui_gateway_leave(&call);

    return copied;
}

/* The pixels with those indexes change colour at once (Q34BMP dibpx after). */
DWORD WINAPI g32_SetDIBColorTable(DWORD hdc, DWORD uStartIndex, DWORD cEntries, const void *pColors)
{
    GuiCall call;
    DWORD set = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint32_t colors = 0;
    GfxColor *table = section_table(&call, hdc, &colors);

    for (uint32_t index = uStartIndex;
         table != NULL && index < colors && index < uStartIndex + cEntries; index++) {
        uint8_t quad[4];

        if (!process_copy_in(quad, (const uint8_t *) pColors + set * 4U, sizeof(quad))) {
            break;
        }
        table[index] = GFX_RGB(quad[2], quad[1], quad[0]);
        set++;
    }
    if (set != 0) {
        uint32_t bitmap = gdi32_own_dc(&call, hdc)->bitmap;

        /* Every byte may now stand for another colour: all of them are read again. */
        user32_bitmap_stale(bitmap);
        user32_bitmap_pull(bitmap);
    }

    gui_gateway_leave(&call);

    return set;
}

/* Every GDI call here is done when it returns: there is nothing to flush. */
BOOL WINAPI g32_GdiFlush(void)
{
    return TRUE;
}

/*
 * A bitmap made from a packed DIB in a program's memory, as LoadBitmapA
 * makes one from a resource: monochrome for one bit with a black and white
 * table, the screen's depth for any other (Q34BMP load). A one-bit DIB of
 * other colours keeps them: CARDS.DLL's red number cards are one bit, red
 * and white, and Windows 95 draws them red. Only black then white makes a
 * monochrome bitmap, as Wine decides (PROVISIONAL for white then black).
 */
static void put_u32_at(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1U] = (uint8_t) (value >> 8);
    out[offset + 2U] = (uint8_t) (value >> 16);
    out[offset + 3U] = (uint8_t) (value >> 24);
}

uint32_t gdi32_pack_bitmap(DWORD bitmap, uint8_t *out, uint32_t capacity)
{
    GfxSurface surface;

    if (!user32_bitmap_surface(bitmap, &surface)) {
        return 0;
    }

    uint32_t stride = (surface.width * 3U + 3U) & ~3U;
    uint32_t size = 40U + stride * surface.height;

    if (out == NULL || size > capacity) {
        return size;
    }
    memset(out, 0, size);
    put_u32_at(out, 0, 40U);
    put_u32_at(out, 4, surface.width);
    put_u32_at(out, 8, surface.height);
    out[12] = 1;
    out[14] = 24;
    put_u32_at(out, 20, stride * surface.height);
    for (uint32_t y = 0; y < surface.height; y++) {
        uint8_t *row = out + 40U + (surface.height - 1U - y) * stride;

        for (uint32_t x = 0; x < surface.width; x++) {
            GfxColor color = gfx_surface_read(&surface, x, y);

            row[x * 3U] = (uint8_t) GFX_COLOR_BLUE(color);
            row[x * 3U + 1U] = (uint8_t) GFX_COLOR_GREEN(color);
            row[x * 3U + 2U] = (uint8_t) GFX_COLOR_RED(color);
        }
    }

    return size;
}

/* fdwInit's one flag: the bits are set from the DIB given. */
#define CBM_INIT 0x04U

/*
 * A bitmap compatible with the DC, as CreateCompatibleBitmap makes one: in a
 * memory DC that still has its first bitmap, a monochrome one. Its size is
 * the header's, a BITMAPCOREHEADER's or a BITMAPINFOHEADER's, upside down or
 * not; with CBM_INIT its rows are set from the bits as SetDIBits sets them.
 * A header that cannot be read answers 0 (PROVISIONAL: Q100GDI).
 */
DWORD WINAPI g32_CreateDIBitmap(DWORD hdc, const void *lpbmih, DWORD fdwInit, const void *lpbInit,
                                const void *lpbmi, DWORD fuUsage)
{
    uint32_t header[3];
    LONG width;
    LONG height;

    if (!process_copy_in(header, lpbmih, sizeof(header))) {
        return 0;
    }
    if (header[0] == 12U) {
        width = (LONG) (header[1] & 0xFFFFU);
        height = (LONG) (header[1] >> 16);
    } else {
        width = (LONG) header[1];
        height = (LONG) header[2];
    }
    if (height < 0) {
        height = -height;
    }

    DWORD bitmap = g32_CreateCompatibleBitmap(hdc, width, height);

    if (bitmap != 0 && (fdwInit & CBM_INIT) != 0 && lpbInit != NULL && lpbmi != NULL) {
        (void) g32_SetDIBits(hdc, bitmap, 0, (DWORD) height, lpbInit, lpbmi, fuUsage);
    }

    return bitmap;
}

bool gdi32_packed_surface(const void *packed, uint32_t usage, PhysRange *range_out,
                          GfxSurface *surface_out)
{
    return dib_read(packed, usage, 0, &dib) &&
           dib_surface(&dib, (const uint8_t *) packed + dib.header_bytes, 0, dib.height,
                       gfx_rect(0, 0, (int32_t) dib.width, (int32_t) dib.height), range_out,
                       surface_out);
}

uint32_t gdi32_bitmap_from_packed(uint32_t pid, const void *packed)
{
    return gdi32_bitmap_from_dib(pid, packed, NULL);
}

uint32_t gdi32_bitmap_from_dib(uint32_t pid, const void *header, const void *pixels)
{
    GfxSurface surface;
    GuiGdiBitmapInfo info;

    if (!dib_read(header, DIB_RGB_COLORS, 0, &dib)) {
        return 0;
    }

    const uint8_t *bits = pixels != NULL ? pixels : (const uint8_t *) header + dib.header_bytes;

    if (!dib_unpack(&dib, bits)) {
        return 0;
    }
    bool black_and_white = dib.bits == 1U && dib.colors >= 2U && dib.table[0] == GFX_RGB(0, 0, 0) &&
                           dib.table[1] == GFX_RGB(0xFF, 0xFF, 0xFF);

    device_info(&info, dib.width, dib.height, black_and_white);

    uint32_t handle = user32_bitmap_create(pid, &info);
    GfxRowFormat format = dib_format(&dib);

    if (handle == 0 || !user32_bitmap_surface(handle, &surface)) {
        dib_done();
        return handle;
    }
    for (uint32_t scan = 0; scan < dib.height; scan++) {
        if (!dib_scan(&dib, bits, scan)) {
            break;
        }

        gfx_row_read_run(row, 0, dib.width, &format,
                         gfx_surface_row(&surface, dib_row_of(&dib, scan)));
    }
    user32_bitmap_settle(handle, gfx_surface_bounds(&surface));
    dib_done();

    return handle;
}
