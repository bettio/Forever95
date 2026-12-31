/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1994 David W. Metcalfe (functions marked "From Wine")
 * Copyright 1996 Niels de Carpentier (functions marked "From Wine")
 * Copyright 1996 Albrecht Kleine (functions marked "From Wine")
 * Copyright 1996 Huw Davies (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

/*
 * Metafiles in memory (ADR-250). A metafile DC records what is drawn on it
 * as Windows lays a metafile out, in a block of its owner's Global memory: a
 * METAHEADER, then each record, its size in words, its function and its
 * parameters, the call's last argument first. The calls recorded are those
 * that a program has made on one: what it sets, the lines, shapes and pixels
 * it draws (Q121MFR), and PatBlt, BitBlt and StretchBlt, whose source bitmap
 * goes in whole as a 24-bit DIB, as Wine records one (PROVISIONAL: Q100GDI). A
 * recorded call answers TRUE, never what was set before, as a metafile DC
 * keeps no state. Any other call on a metafile DC, and a metafile on disk, are
 * traps as ADR-026's are, until a program needs them.
 */

#include "gdi32.h"

#include "bitmap.h"
#include "gdi32_internal.h"
#include "gdi32_registry.h"
#include "global_memory.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "libk.h"
#include "process.h"
#include "surface.h"
#include "syscall.h"
#include "user32_internal.h"
#include "user32_registry.h"

/* A METAHEADER: a metafile in memory, nine words long, of Windows 3.0's version. */
#define HEADER_SIZE 18U
#define HEADER_WORDS 9U
#define MEMORY_METAFILE 1U
#define DISK_METAFILE 2U
#define METAFILE_VERSION 0x0300U

/* A record's head: its size in words, a DWORD, then its function. */
#define RECORD_HEAD 6U
#define RECORD_MOST_PARAMETERS 11U
/* The words before the DIB of the records that have one after them. */
#define STRETCHDIB_PARAMETERS 11U
#define SETDIBTODEV_PARAMETERS 9U

/* The DIB a blt records: a BITMAPINFOHEADER, then 24-bit rows from the bottom up. */
#define DIB_HEADER_SIZE 40U

/* A blt's record with no source bitmap, as MS-WMF lays one out: a reserved word inside. */
#define DIBBITBLT_BARE_WORDS 12U
#define DIBSTRETCHBLT_BARE_WORDS 14U

/* The parameters before a blt's DIB: its ROP's two words and six or eight more. */
#define DIBBITBLT_PARAMETERS 8U
#define DIBSTRETCHBLT_PARAMETERS 10U

#define BLOCK_GRANULE 256U

/* GetCurrentObject's kinds. */
#define OBJ_PEN_TYPE 1U
#define OBJ_BRUSH_TYPE 2U
#define OBJ_FONT_TYPE 6U
#define COPY_CHUNK 512U
/* No object's handle: a slot whose object was deleted while it was selected. */
#define SLOT_OF_A_DELETED 1U
/* Which escape it is and how many bytes it gives, before those. */
#define ESCAPE_HEAD 4U

/* USER32's calls are numbered from 0x1000 and GDI32's from 0x2000 (syscall.c). */
#define USER32_NAMESPACE 1U
#define GDI32_NAMESPACE 2U

/* Where a DIB record's bits go: StretchDIBits' rectangles. */
typedef struct Placed
{
    LONG x;
    LONG y;
    LONG width;
    LONG height;
    LONG source_x;
    LONG source_y;
    LONG source_width;
    LONG source_height;
} Placed;

static void put_u16(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1U] = (uint8_t) (value >> 8);
}

static void put_u32(uint8_t *out, uint32_t offset, uint32_t value)
{
    put_u16(out, offset, value);
    put_u16(out, offset + 2U, value >> 16);
}

static uint32_t get_u16(const uint8_t *in, uint32_t offset)
{
    return (uint32_t) in[offset] | ((uint32_t) in[offset + 1U] << 8);
}

static uint32_t get_u32(const uint8_t *in, uint32_t offset)
{
    return get_u16(in, offset) | (get_u16(in, offset + 2U) << 16);
}

/* A record's parameter, as the signed word it is. */
static LONG parameter(const uint8_t *record, uint32_t index)
{
    return (LONG) (int16_t) (uint16_t) get_u16(record, RECORD_HEAD + 2U * index);
}

static GuiGdiObject *metafile_dc_of(const GuiCall *call, DWORD hdc)
{
    return gui_gdi_get_owned(&user32_desktop()->gdi, hdc, GuiGdiMetafileDc, call->context.pid);
}

static GuiGdiObject *metafile_of(const GuiCall *call, DWORD hmf)
{
    return gui_gdi_get_owned(&user32_desktop()->gdi, hmf, GuiGdiMetafile, call->context.pid);
}

/* Bytes put at @p offset into a block of the caller's Global memory. */
static bool write_at(GlobalMemory *global, uint32_t block, uint32_t offset, const void *bytes,
                     uint32_t count)
{
    uint32_t pointer = 0;
    bool locked = false;

    if (global_lock(global, block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    bool written = process_copy_out((void *) (uintptr_t) (pointer + offset), bytes, count);

    (void) global_unlock(global, block, &locked);

    return written;
}

/* Room after the records for @p more bytes, the block grown by half again at least. */
static bool reserve(GlobalMemory *global, const GuiGdiMetafileInfo *records, uint32_t more)
{
    uint32_t capacity = 0;
    uint32_t wanted = records->size + more;
    uint32_t handle = 0;

    if (wanted < more || global_size(global, records->block, &capacity) != GlobalOk) {
        return false;
    }
    if (wanted <= capacity) {
        return true;
    }

    uint32_t grown = capacity + capacity / 2U > wanted ? capacity + capacity / 2U : wanted;

    grown = (grown + BLOCK_GRANULE - 1U) / BLOCK_GRANULE * BLOCK_GRANULE;

    return global_realloc(global, records->block, grown, 0, &handle) == GlobalOk &&
           handle == records->block;
}

/* @p objects is mtNoObjects: the most objects the records hold at once. */
static bool write_header(GlobalMemory *global, const GuiGdiMetafileInfo *records, uint32_t objects)
{
    uint8_t header[HEADER_SIZE];

    memset(header, 0, sizeof(header));
    put_u16(header, 0, MEMORY_METAFILE);
    put_u16(header, 2, HEADER_WORDS);
    put_u16(header, 4, METAFILE_VERSION);
    put_u32(header, 6, records->size / 2U);
    put_u16(header, 10, objects);
    put_u32(header, 12, records->largest);

    return write_at(global, records->block, 0, header, sizeof(header));
}

/*
 * What a metafile DC keeps beside its records, in its owner's Global memory
 * as they are (ADR-257): the object each slot of the records' table holds,
 * the most slots used at once (the header's mtNoObjects), and the font, pen,
 * brush and palette selected, which the next of its kind answers (Q100META,
 * Q121MFR).
 */
#define METAFILE_SLOTS 16U

typedef struct MetafileState
{
    uint32_t objects[METAFILE_SLOTS];
    uint32_t slots;
    uint32_t font;
    uint32_t pen;
    uint32_t brush;
    uint32_t palette;
} MetafileState;

static bool state_read(GlobalMemory *global, uint32_t block, MetafileState *state)
{
    uint32_t pointer = 0;
    bool locked = false;
    bool read = global_lock(global, block, &pointer) == GlobalOk && pointer != 0 &&
                process_copy_in(state, (const void *) (uintptr_t) pointer, sizeof(*state));

    (void) global_unlock(global, block, &locked);

    return read;
}

static bool state_write(GlobalMemory *global, uint32_t block, const MetafileState *state)
{
    return write_at(global, block, 0, state, sizeof(*state));
}

/* A record's head and its @p count parameters, laid out in @p out; its size in bytes. */
static uint32_t lay_out(uint8_t *out, uint32_t function, const uint32_t *parameters, uint32_t count,
                        uint32_t size)
{
    put_u32(out, 0, size / 2U);
    put_u16(out, 4, function);
    for (uint32_t index = 0; index < count; index++) {
        put_u16(out, RECORD_HEAD + 2U * index, parameters[index]);
    }

    return RECORD_HEAD + 2U * count;
}

static void grew(GuiGdiMetafileInfo *records, uint32_t size)
{
    records->size += size;
    if (size / 2U > records->largest) {
        records->largest = size / 2U;
    }
}

static bool append(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                   const uint32_t *parameters, uint32_t count)
{
    uint8_t bytes[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS];
    uint32_t size = RECORD_HEAD + 2U * count;

    (void) lay_out(bytes, function, parameters, count, size);
    if (!reserve(global, records, size) ||
        !write_at(global, records->block, records->size, bytes, size)) {
        return false;
    }
    grew(records, size);

    return true;
}

/* A record of any length: its head, then @p length bytes of parameters, padded to a word. */
static bool append_bytes(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                         const uint8_t *parameters, uint32_t length)
{
    static const uint8_t zero;
    uint8_t head[RECORD_HEAD];
    uint32_t padded = (length + 1U) & ~1U;
    uint32_t size = RECORD_HEAD + padded;

    put_u32(head, 0, size / 2U);
    put_u16(head, 4, function);
    if (!reserve(global, records, size) ||
        !write_at(global, records->block, records->size, head, sizeof(head)) ||
        (length != 0 &&
         !write_at(global, records->block, records->size + RECORD_HEAD, parameters, length)) ||
        (padded != length &&
         !write_at(global, records->block, records->size + RECORD_HEAD + length, &zero, 1))) {
        return false;
    }
    grew(records, size);

    return true;
}

/* One row of a surface as a DIB's 24-bit row, padded to its stride, at @p address. */
static bool put_row(const GfxSurface *surface, uint32_t y, uint32_t address, uint32_t stride)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t filled = 0;
    uint32_t done = 0;

    for (uint32_t x = 0; x < surface->width; x++) {
        GfxColor color = gfx_surface_read(surface, x, y);

        chunk[filled++] = (uint8_t) GFX_COLOR_BLUE(color);
        chunk[filled++] = (uint8_t) GFX_COLOR_GREEN(color);
        chunk[filled++] = (uint8_t) GFX_COLOR_RED(color);
        if (filled + 3U > COPY_CHUNK) {
            if (!process_copy_out((void *) (uintptr_t) (address + done), chunk, filled)) {
                return false;
            }
            done += filled;
            filled = 0;
        }
    }
    while (done + filled < stride) {
        chunk[filled++] = 0;
    }

    return filled == 0 || process_copy_out((void *) (uintptr_t) (address + done), chunk, filled);
}

/*
 * A blt's record with its source bitmap, all of it, as a 24-bit DIB: a DIB
 * section's as its program's bytes hold it now.
 */
static bool append_with_dib(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                            const uint32_t *parameters, uint32_t count, DWORD bitmap)
{
    GfxSurface surface;

    user32_bitmap_pull(bitmap);
    if (!user32_bitmap_surface(bitmap, &surface)) {
        return false;
    }

    uint32_t stride = (surface.width * 3U + 3U) & ~3U;
    uint32_t image = stride * surface.height;
    uint32_t size = RECORD_HEAD + 2U * count + DIB_HEADER_SIZE + image;
    uint8_t bytes[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS + DIB_HEADER_SIZE];
    uint32_t pointer = 0;
    bool locked = false;

    memset(bytes, 0, sizeof(bytes));

    uint32_t head = lay_out(bytes, function, parameters, count, size);

    put_u32(bytes, head, DIB_HEADER_SIZE);
    put_u32(bytes, head + 4U, surface.width);
    put_u32(bytes, head + 8U, surface.height);
    put_u16(bytes, head + 12U, 1);
    put_u16(bytes, head + 14U, 24);
    put_u32(bytes, head + 20U, image);
    if (!reserve(global, records, size) ||
        global_lock(global, records->block, &pointer) != GlobalOk || pointer == 0) {
        return false;
    }

    uint32_t rows = pointer + records->size + head + DIB_HEADER_SIZE;
    bool written = process_copy_out((void *) (uintptr_t) (pointer + records->size), bytes,
                                    head + DIB_HEADER_SIZE);

    for (uint32_t row = 0; written && row < surface.height; row++) {
        written = put_row(&surface, surface.height - 1U - row, rows + row * stride, stride);
    }
    (void) global_unlock(global, records->block, &locked);
    if (written) {
        grew(records, size);
    }

    return written;
}

bool gdi32_metafile_record(DWORD hdc, uint32_t function, const uint32_t *parameters, uint32_t count,
                           BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        *done_out = global != NULL && append(global, &meta->metafile, function, parameters, count)
                        ? TRUE
                        : FALSE;
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

BOOL gdi32_metafile_told(BOOL recorded, void *lpPair)
{
    static const LONG told[2] = {1, 0};

    if (recorded && lpPair != NULL) {
        (void) process_copy_out(lpPair, told, sizeof(told));
    }

    return recorded;
}

static bool append_points(GlobalMemory *global, GuiGdiMetafileInfo *records, uint32_t function,
                          const POINT *lpPoints, uint32_t count)
{
    uint32_t taken = count * (uint32_t) sizeof(POINT);
    uint32_t size = 2U + 4U * count;
    POINT *points = user32_room_take(taken + size);

    if (points == NULL) {
        return false;
    }

    uint8_t *words = (uint8_t *) &points[count];
    bool written = process_copy_in(points, lpPoints, taken);

    put_u16(words, 0, count);
    for (uint32_t index = 0; written && index < count; index++) {
        put_u16(words, 2U + 4U * index, (uint32_t) points[index].x);
        put_u16(words, 4U + 4U * index, (uint32_t) points[index].y);
    }
    written = written && append_bytes(global, records, function, words, size);
    user32_room_give(points);

    return written;
}

/* A count that a record's word cannot hold is refused, and one of no point (PROVISIONAL). */
bool gdi32_metafile_points(DWORD hdc, uint32_t function, const POINT *lpPoints, LONG count,
                           BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        *done_out =
            global != NULL && count > 0 && count <= INT16_MAX &&
                    append_points(global, &meta->metafile, function, lpPoints, (uint32_t) count)
                ? TRUE
                : FALSE;
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

/*
 * A blt whose ROP reads no source keeps no bitmap. One that does needs a
 * memory DC of the caller's as its source, its bitmap recorded whole and the
 * source rectangle in the source DC's own coordinates; a window's DC answers
 * FALSE, as it holds no bitmap (PROVISIONAL: Wine's answer).
 */
bool gdi32_metafile_blt(DWORD hdc, const Gdi32Blt *blt, BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();
    bool reads = gfx_rop3_uses_source((uint8_t) (blt->rop >> 16));
    const GuiDc *source = reads ? gui_dc_find(&user32_desktop()->dcs, blt->source) : NULL;
    uint32_t low = blt->rop & 0xFFFFU;
    uint32_t high = blt->rop >> 16;
    bool done = false;

    if (meta == NULL) {
        gui_gateway_leave(&call);
        return false;
    }
    if (global != NULL && !reads && blt->stretch) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_height,
                                       (uint32_t) blt->source_width,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       0,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append(global, &meta->metafile, META_DIBSTRETCHBLT, parameters, 11);
    } else if (global != NULL && !reads) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       0,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append(global, &meta->metafile, META_DIBBITBLT, parameters, 9);
    } else if (global != NULL && source != NULL && source->owner_pid == call.context.pid &&
               source->memory && blt->stretch) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_height,
                                       (uint32_t) blt->source_width,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append_with_dib(global, &meta->metafile, META_DIBSTRETCHBLT, parameters,
                               DIBSTRETCHBLT_PARAMETERS, source->bitmap);
    } else if (global != NULL && source != NULL && source->owner_pid == call.context.pid &&
               source->memory) {
        const uint32_t parameters[] = {low,
                                       high,
                                       (uint32_t) blt->source_y,
                                       (uint32_t) blt->source_x,
                                       (uint32_t) blt->height,
                                       (uint32_t) blt->width,
                                       (uint32_t) blt->y,
                                       (uint32_t) blt->x};

        done = append_with_dib(global, &meta->metafile, META_DIBBITBLT, parameters,
                               DIBBITBLT_PARAMETERS, source->bitmap);
    }
    *done_out = done ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return true;
}

bool gdi32_metafile_delete_dc(DWORD hdc, BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        if (global != NULL) {
            (void) global_free(global, meta->metafile.state);
            (void) global_free(global, meta->metafile.block);
        }
        *done_out = gui_gdi_delete(&user32_desktop()->gdi, hdc, false, NULL, NULL) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

/*
 * A LOGFONTA's fields as LOGFONT16 lays them out: its face at 18, of which a
 * record has the name, its NUL and one byte more, to a whole word (Q100META).
 */
#define LOGFONT16_FACE_AT 18U
#define LOGFONT16_FACE_SIZE 32U
#define FONT_RECORD_SIZE (LOGFONT16_FACE_AT + LOGFONT16_FACE_SIZE + 2U)
/* A LOGPEN16's five words and one more, whose value means nothing (Q121MFR): 0 here. */
#define PEN_RECORD_SIZE 12U
#define LOGBRUSH16_SIZE 8U
#define PS_SOLID_STYLE 0U
#define PS_NULL_STYLE 5U
#define BRUSH_STYLE_SOLID 0U
#define BRUSH_STYLE_NULL 1U
#define BRUSH_STYLE_HATCHED 2U

static uint32_t logfont16(const uint8_t *logfont, uint8_t *out)
{
    for (uint32_t field = 0; field < 5U; field++) {
        put_u16(out, 2U * field, get_u32(logfont, 4U * field));
    }
    memcpy(out + 10U, logfont + 20U, 8U);

    uint32_t length = 0;

    while (length < LOGFONT16_FACE_SIZE - 1U && logfont[28U + length] != 0) {
        out[LOGFONT16_FACE_AT + length] = logfont[28U + length];
        length++;
    }

    return LOGFONT16_FACE_AT + ((length + 3U) & ~1U);
}

/*
 * The record that makes an object as a metafile keeps it: a font's LOGFONT16,
 * a pen's LOGPEN16 and a solid or hatched brush's LOGBRUSH16, their colours the
 * COLORREFs as given (Q100META selpen, selbrush). A pattern brush makes none
 * here, and its selection is refused (PROVISIONAL: Q100META).
 */
static bool append_create(GlobalMemory *global, GuiGdiMetafileInfo *records,
                          const GuiGdiObject *object)
{
    uint8_t bytes[FONT_RECORD_SIZE];

    memset(bytes, 0, sizeof(bytes));
    switch (object->kind) {
    case GuiGdiFont:
        return append_bytes(global, records, META_CREATEFONTINDIRECT, bytes,
                            logfont16(object->logfont, bytes));
    case GuiGdiPen:
        put_u16(bytes, 0, object->visible ? PS_SOLID_STYLE : PS_NULL_STYLE);
        put_u16(bytes, 2, object->width);
        put_u32(bytes, 6, gui_gdi_given_color(object->color));
        return append_bytes(global, records, META_CREATEPENINDIRECT, bytes, PEN_RECORD_SIZE);
    case GuiGdiBrush:
        if (object->pattern || object->pattern_bitmap != 0) {
            return false;
        }
        put_u16(bytes, 0, object->style);
        put_u32(bytes, 2, gui_gdi_given_color(object->color));
        put_u16(bytes, 6, object->hatch);
        return append_bytes(global, records, META_CREATEBRUSHINDIRECT, bytes, LOGBRUSH16_SIZE);
    default:
        return false;
    }
}

/* A palette's record is its LOGPALETTE, the default one's twenty colours too (Q121MFR). */
static bool append_palette(GlobalMemory *global, GuiGdiMetafileInfo *records, DWORD palette)
{
    uint32_t size = gdi32_palette_logpalette(palette, NULL, 0);
    uint8_t *logpalette = size != 0 ? user32_room_take(size) : NULL;

    if (logpalette == NULL) {
        return false;
    }

    bool written = gdi32_palette_logpalette(palette, logpalette, size) == size &&
                   append_bytes(global, records, META_CREATEPALETTE, logpalette, size);

    user32_room_give(logpalette);

    return written;
}

static uint32_t *selected_of(MetafileState *state, gui_gdi_kind_t kind)
{
    switch (kind) {
    case GuiGdiFont:
        return &state->font;
    case GuiGdiPen:
        return &state->pen;
    case GuiGdiPalette:
        return &state->palette;
    default:
        return &state->brush;
    }
}

/* What a metafile DC answers for its first selection of each kind: the DC's own default's. */
static uint32_t default_of(gui_gdi_kind_t kind)
{
    return gui_gdi_stock(kind == GuiGdiFont      ? GUI_STOCK_SYSTEM_FONT
                         : kind == GuiGdiPen     ? GUI_STOCK_BLACK_PEN
                         : kind == GuiGdiPalette ? GUI_STOCK_DEFAULT_PALETTE
                                                 : GUI_STOCK_WHITE_BRUSH);
}

/*
 * An object goes into the records' table once, in the lowest free slot, the
 * record that makes it first, and every selection after names its slot; the
 * answer is the object of its kind selected before. A bitmap is refused with 0
 * (Q100META); so is a palette but by SelectPalette, and by that anything else
 * (Q121MFR). Windows 95 keeps a region too, answering 1, and takes more objects
 * than there are slots here (Q100META): both are refused, STAND-IN until a
 * program needs them.
 */
static bool select_in(DWORD hdc, DWORD object, bool palette, DWORD *answer_out)
{
    GuiCall call;
    GuiGdiObject chosen;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();
    MetafileState state;

    if (meta == NULL) {
        gui_gateway_leave(&call);
        return false;
    }
    *answer_out = 0;
    if (global != NULL && gui_gdi_find(&user32_desktop()->gdi, object, &chosen) &&
        (palette ? chosen.kind == GuiGdiPalette
                 : chosen.kind == GuiGdiFont || chosen.kind == GuiGdiPen ||
                       chosen.kind == GuiGdiBrush) &&
        state_read(global, meta->metafile.state, &state)) {
        uint32_t slot = 0;
        uint32_t free_slot = METAFILE_SLOTS;

        while (slot < METAFILE_SLOTS && state.objects[slot] != object) {
            free_slot = free_slot == METAFILE_SLOTS && state.objects[slot] == 0 ? slot : free_slot;
            slot++;
        }
        bool made = slot < METAFILE_SLOTS;

        if (!made && free_slot < METAFILE_SLOTS &&
            (palette ? append_palette(global, &meta->metafile, object)
                     : append_create(global, &meta->metafile, &chosen))) {
            slot = free_slot;
            state.objects[slot] = object;
            state.slots = slot + 1U > state.slots ? slot + 1U : state.slots;
            made = true;
        }

        const uint32_t index[] = {slot};

        if (made && append(global, &meta->metafile,
                           palette ? META_SELECTPALETTE : META_SELECTOBJECT, index, 1)) {
            uint32_t *selected = selected_of(&state, chosen.kind);

            *answer_out = *selected != 0 ? *selected : default_of(chosen.kind);
            *selected = object;
            (void) state_write(global, meta->metafile.state, &state);
        }
    }

    gui_gateway_leave(&call);

    return true;
}

bool gdi32_metafile_select(DWORD hdc, DWORD object, DWORD *answer_out)
{
    return select_in(hdc, object, false, answer_out);
}

bool gdi32_metafile_palette(DWORD hdc, DWORD palette, DWORD *answer_out)
{
    return select_in(hdc, palette, true, answer_out);
}

/*
 * An escape is kept with what it is given, whichever it is, and answers 1; one
 * that says it gives something and gives nothing answers 0 and is not kept
 * (Q121MFR), and so is one that gives more than a record can say
 * (PROVISIONAL). What an escape would give back is no answer on Windows 95
 * either, and is left alone.
 */
bool gdi32_metafile_escape(DWORD hdc, LONG escape, LONG length, const void *lpData,
                           LONG *answer_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        bool gives = length > 0 && length <= INT16_MAX && lpData != NULL;
        uint32_t size = ESCAPE_HEAD + (gives ? (uint32_t) length : 0);
        uint8_t *words = gives || length == 0 ? user32_room_take(size) : NULL;

        *answer_out = 0;
        if (words != NULL) {
            put_u16(words, 0, (uint32_t) escape);
            put_u16(words, 2, (uint32_t) length);
            if ((!gives || process_copy_in(words + ESCAPE_HEAD, lpData, (uint32_t) length)) &&
                global != NULL && append_bytes(global, &meta->metafile, META_ESCAPE, words, size)) {
                *answer_out = 1;
            }
            user32_room_give(words);
        }
    }

    gui_gateway_leave(&call);

    return meta != NULL;
}

/*
 * An object deleted while a metafile DC's records hold it is deleted in them
 * too, its slot free again for the next. But one that is selected there leaves
 * no record: its slot stays taken, and it is still what the next of its kind
 * answers (Q100MRSK delopen, Q121MFR). A stock object never goes, and leaves
 * none either.
 */
void gdi32_metafile_forget(DWORD object)
{
    GuiCall call;
    uint32_t cursor = 0;
    GuiGdiObject *meta;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GlobalMemory *global = process_global_memory();
    bool goes = gui_gdi_get(&user32_desktop()->gdi, object) != NULL;

    while (goes && global != NULL &&
           (meta = gui_gdi_next_owned(&user32_desktop()->gdi, &cursor, GuiGdiMetafileDc,
                                      call.context.pid)) != NULL) {
        MetafileState state;

        if (!state_read(global, meta->metafile.state, &state)) {
            continue;
        }

        bool selected = object == state.font || object == state.pen || object == state.brush ||
                        object == state.palette;

        for (uint32_t slot = 0; slot < METAFILE_SLOTS; slot++) {
            const uint32_t index[] = {slot};

            if (state.objects[slot] == object &&
                (selected || append(global, &meta->metafile, META_DELETEOBJECT, index, 1))) {
                state.objects[slot] = selected ? SLOT_OF_A_DELETED : 0;
            }
        }
        (void) state_write(global, meta->metafile.state, &state);
    }

    gui_gateway_leave(&call);
}

/* The longest text a metafile DC records in one call (PROVISIONAL). */
#define TEXT_RECORD_MOST 512U

static uint8_t text_record[8U + 8U + TEXT_RECORD_MOST + 1U + 2U * TEXT_RECORD_MOST];
static LONG text_advances[TEXT_RECORD_MOST];

/*
 * TextOutA as META_TEXTOUT lays it out: the count, the text padded to a
 * word, y, x; ExtTextOutA as META_EXTTEXTOUT does: y, x, the count and the
 * options, the rectangle when the options use one, the text padded to a
 * word, and each advance as a word when there are any.
 */
bool gdi32_metafile_text(DWORD hdc, LONG x, LONG y, DWORD options, const RECT *rect,
                         const char *string, DWORD count, const LONG *dx, bool extended,
                         BOOL *done_out)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta == NULL) {
        gui_gateway_leave(&call);
        return false;
    }

    bool has_rect = extended && rect != NULL && (options & (ETO_OPAQUE | ETO_CLIPPED)) != 0;
    uint32_t padded = (count + 1U) & ~1U;
    uint32_t at = 0;
    RECT box = {0, 0, 0, 0};

    *done_out = FALSE;
    if (global != NULL && count <= TEXT_RECORD_MOST &&
        (!has_rect || process_copy_in(&box, rect, sizeof(box))) &&
        (count == 0 || process_copy_in(text_record + (extended ? 8U + (has_rect ? 8U : 0U) : 2U),
                                       string, count)) &&
        (!extended || dx == NULL || count == 0 ||
         process_copy_in(text_advances, dx, count * sizeof(LONG)))) {
        if (extended) {
            put_u16(text_record, 0, (uint32_t) y);
            put_u16(text_record, 2, (uint32_t) x);
            put_u16(text_record, 4, count);
            put_u16(text_record, 6, options);
            at = 8U;
            if (has_rect) {
                put_u16(text_record, 8, (uint32_t) box.left);
                put_u16(text_record, 10, (uint32_t) box.top);
                put_u16(text_record, 12, (uint32_t) box.right);
                put_u16(text_record, 14, (uint32_t) box.bottom);
                at += 8U;
            }
            if (padded != count) {
                text_record[at + count] = 0;
            }
            at += padded;
            for (uint32_t index = 0; dx != NULL && index < count; index++) {
                put_u16(text_record, at, (uint32_t) text_advances[index]);
                at += 2U;
            }
        } else {
            put_u16(text_record, 0, count);
            if (padded != count) {
                text_record[2U + count] = 0;
            }
            at = 2U + padded;
            put_u16(text_record, at, (uint32_t) y);
            put_u16(text_record, at + 2U, (uint32_t) x);
            at += 4U;
        }
        *done_out = append_bytes(global, &meta->metafile, extended ? META_EXTTEXTOUT : META_TEXTOUT,
                                 text_record, at)
                        ? TRUE
                        : FALSE;
    }

    gui_gateway_leave(&call);

    return true;
}

bool gdi32_metafile_dc(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    bool found = metafile_dc_of(&call, hdc) != NULL;

    gui_gateway_leave(&call);

    return found;
}

bool gdi32_metafile_kind(const GuiGdiObject *object)
{
    return object->kind == GuiGdiMetafileDc || object->kind == GuiGdiMetafile;
}

/* The call being served, by its export's name. */
static const char *serving(void)
{
    const TrapFrame *frame = syscall_frame();
    const char *name = NULL;

    if (frame != NULL && frame->eax / SYSCALL_NAMESPACE_SIZE == GDI32_NAMESPACE) {
        name = gdi32_registry_name(frame->eax % SYSCALL_NAMESPACE_SIZE);
    } else if (frame != NULL && frame->eax / SYSCALL_NAMESPACE_SIZE == USER32_NAMESPACE) {
        name = user32_registry_name(frame->eax % SYSCALL_NAMESPACE_SIZE);
    }

    return name != NULL ? name : "A call";
}

void gdi32_metafile_refuse(const GuiCall *call, DWORD hdc)
{
    static const char tail[] = " on a metafile DC";
    static char trap[64];
    const char *name = serving();
    uint32_t length = 0;

    if (metafile_dc_of(call, hdc) == NULL) {
        return;
    }
    while (name[length] != '\0' && length + sizeof(tail) < sizeof(trap)) {
        trap[length] = name[length];
        length++;
    }
    memcpy(trap + length, tail, sizeof(tail));
    process_unimplemented(trap);
}

DWORD WINAPI g32_CreateMetaFileA(const char *lpszFile)
{
    GuiCall call;
    GuiGdiMetafileInfo records = {0, HEADER_SIZE, 0, 0};
    DWORD made = 0;

    if (lpszFile != NULL) {
        process_unimplemented("CreateMetaFileA to a file");
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GlobalMemory *global = process_global_memory();

    if (global != NULL &&
        global_alloc(global, GLOBAL_FLAG_MOVEABLE, BLOCK_GRANULE, &records.block) == GlobalOk) {
        if (global_alloc(global, GLOBAL_FLAG_MOVEABLE | GLOBAL_FLAG_ZEROINIT, sizeof(MetafileState),
                         &records.state) == GlobalOk &&
            write_header(global, &records, 0)) {
            made =
                gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, false, records);
        }
        if (made == 0) {
            if (records.state != 0) {
                (void) global_free(global, records.state);
            }
            (void) global_free(global, records.block);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* The DC's records ended and made a metafile; the DC is gone (PROVISIONAL: the SDK's account). */
DWORD WINAPI g32_CloseMetaFile(DWORD hdc)
{
    GuiCall call;
    DWORD made = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiGdiObject *meta = metafile_dc_of(&call, hdc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        GuiGdiMetafileInfo records = meta->metafile;
        MetafileState state;

        records.state = 0;
        if (state_read(global, meta->metafile.state, &state) &&
            append(global, &records, META_EOF, NULL, 0) &&
            write_header(global, &records, state.slots)) {
            made = gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, records);
        }
        if (made != 0) {
            (void) global_free(global, meta->metafile.state);
            (void) gui_gdi_delete(&user32_desktop()->gdi, hdc, false, NULL, NULL);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* @p size bytes from one block of the caller's Global memory to another. */
static bool copy_block(GlobalMemory *global, uint32_t from, uint32_t to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t source = 0;
    uint32_t target = 0;
    bool locked = false;
    bool copied = global_lock(global, from, &source) == GlobalOk && source != 0 &&
                  global_lock(global, to, &target) == GlobalOk && target != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (source + offset), length) &&
                 process_copy_out((void *) (uintptr_t) (target + offset), chunk, length);
    }
    (void) global_unlock(global, from, &locked);
    (void) global_unlock(global, to, &locked);

    return copied;
}

/*
 * A metafile on disk, as CreateMetaFileA's and CopyMetaFileA's file names
 * are: a trap until a program needs one (ADR-026). Acrobat Reader 3.01's
 * installer imports it and never calls it.
 */
DWORD WINAPI g32_GetMetaFileA(const char *lpszFile)
{
    (void) lpszFile;

    process_unimplemented("GetMetaFileA");
}

DWORD WINAPI g32_CopyMetaFileA(DWORD hmfSrc, const char *lpszFile)
{
    GuiCall call;
    DWORD made = 0;

    if (lpszFile != NULL) {
        process_unimplemented("CopyMetaFileA to a file");
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmfSrc);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        GuiGdiMetafileInfo copy = meta->metafile;

        if (global_alloc(global, GLOBAL_FLAG_MOVEABLE, copy.size, &copy.block) == GlobalOk) {
            if (copy_block(global, meta->metafile.block, copy.block, copy.size)) {
                made =
                    gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, copy);
            }
            if (made == 0) {
                (void) global_free(global, copy.block);
            }
        }
    }

    gui_gateway_leave(&call);

    return made;
}

/* @p size bytes of a block of the caller's Global memory to where the program asks. */
static bool copy_from_block(GlobalMemory *global, uint32_t from, void *to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t source = 0;
    bool locked = false;
    bool copied = global_lock(global, from, &source) == GlobalOk && source != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const void *) (uintptr_t) (source + offset), length) &&
                 process_copy_out((uint8_t *) to + offset, chunk, length);
    }
    (void) global_unlock(global, from, &locked);

    return copied;
}

/* And the program's bytes into a block of its Global memory. */
static bool copy_to_block(GlobalMemory *global, const void *from, uint32_t to, uint32_t size)
{
    uint8_t chunk[COPY_CHUNK];
    uint32_t target = 0;
    bool locked = false;
    bool copied = global_lock(global, to, &target) == GlobalOk && target != 0;

    for (uint32_t offset = 0; copied && offset < size; offset += COPY_CHUNK) {
        uint32_t length = size - offset < COPY_CHUNK ? size - offset : COPY_CHUNK;

        copied = process_copy_in(chunk, (const uint8_t *) from + offset, length) &&
                 process_copy_out((void *) (uintptr_t) (target + offset), chunk, length);
    }
    (void) global_unlock(global, to, &locked);

    return copied;
}

/*
 * A metafile's bytes, its header and records, as Windows 95's GDI32 hands them
 * out (Q100MPLY, bitsize): their size for no buffer, 0 for a buffer too small,
 * otherwise the size once they are copied.
 */
DWORD WINAPI g32_GetMetaFileBitsEx(DWORD hmf, DWORD nSize, void *lpvData)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL && global != NULL) {
        uint32_t size = meta->metafile.size;

        if (lpvData == NULL) {
            answer = size;
        } else if (nSize >= size && copy_from_block(global, meta->metafile.block, lpvData, size)) {
            answer = size;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * A metafile in memory made from the program's bytes: its header must be a
 * metafile's, nine words long, and say a size the bytes hold; the copy is
 * marked as in memory, whatever the header said (PROVISIONAL: Q100META).
 */
DWORD WINAPI g32_SetMetaFileBitsEx(DWORD nSize, const void *lpData)
{
    GuiCall call;
    uint8_t header[HEADER_SIZE];
    DWORD made = 0;

    if (nSize < HEADER_SIZE || !process_copy_in(header, lpData, sizeof(header))) {
        return 0;
    }

    uint32_t type = get_u16(header, 0);
    uint32_t size = get_u32(header, 6) * 2U;

    if ((type != MEMORY_METAFILE && type != DISK_METAFILE) || get_u16(header, 2) != HEADER_WORDS ||
        size < HEADER_SIZE || size > nSize) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GlobalMemory *global = process_global_memory();
    GuiGdiMetafileInfo records = {0, size, get_u32(header, 12), 0};

    if (global != NULL &&
        global_alloc(global, GLOBAL_FLAG_MOVEABLE, size, &records.block) == GlobalOk) {
        put_u16(header, 0, MEMORY_METAFILE);
        if (copy_to_block(global, lpData, records.block, size) &&
            write_at(global, records.block, 0, header, 2)) {
            made = gui_gdi_create_metafile(&user32_desktop()->gdi, call.context.pid, true, records);
        }
        if (made == 0) {
            (void) global_free(global, records.block);
        }
    }

    gui_gateway_leave(&call);

    return made;
}

BOOL WINAPI g32_DeleteMetaFile(DWORD hmf)
{
    GuiCall call;
    BOOL deleted = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta != NULL) {
        if (global != NULL) {
            (void) global_free(global, meta->metafile.block);
        }
        deleted = gui_gdi_delete(&user32_desktop()->gdi, hmf, false, NULL, NULL) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return deleted;
}

/* Where a record's DIB has its bits, past the header and the table, and its height; 0 for none. */
static uint32_t dib_bits(uint32_t info, uint32_t usage, int32_t *height_out)
{
    uint8_t header[DIB_HEADER_SIZE];

    if (!process_copy_in(header, (const void *) (uintptr_t) info, sizeof(header)) ||
        get_u32(header, 0) != DIB_HEADER_SIZE) {
        return 0;
    }

    uint32_t bits = get_u16(header, 14);
    uint32_t compression = get_u32(header, 16);
    uint32_t used = get_u32(header, 32);
    uint32_t table = bits <= 8U
                         ? (used != 0 ? used : 1U << bits) * (usage == DIB_RGB_COLORS ? 4U : 2U)
                     : compression == BI_BITFIELDS ? 12U
                                                   : 0U;

    *height_out = (int32_t) get_u32(header, 8);

    return info + DIB_HEADER_SIZE + table;
}

/*
 * A DIB record's bits as StretchDIBits draws them. The record of a blit
 * keeps the source's y from its top, as the source DC had it; StretchDIBits
 * counts a bottom-up DIB's from its bottom, and its own record does too.
 */
static BOOL play_dib(DWORD hdc, uint32_t info, const Placed *placed, bool from_top, uint32_t usage,
                     DWORD rop)
{
    int32_t height;
    uint32_t bits = dib_bits(info, usage, &height);
    LONG source_y = from_top && height > 0 ? height - placed->source_y - placed->source_height
                                           : placed->source_y;

    return bits != 0 && g32_StretchDIBits(hdc, placed->x, placed->y, placed->width, placed->height,
                                          placed->source_x, source_y, placed->source_width,
                                          placed->source_height, (const void *) (uintptr_t) bits,
                                          (const void *) (uintptr_t) info, usage, rop) != 0
               ? TRUE
               : FALSE;
}

/* A DIB record's rectangles: a BitBlt's source is as large as its destination. */
static BOOL play_blt(DWORD hdc, uint32_t address, const uint8_t *record, bool stretch, DWORD rop)
{
    Placed placed;

    if (stretch) {
        placed = (Placed) {parameter(record, 9), parameter(record, 8), parameter(record, 7),
                           parameter(record, 6), parameter(record, 5), parameter(record, 4),
                           parameter(record, 3), parameter(record, 2)};
    } else {
        placed = (Placed) {parameter(record, 7), parameter(record, 6), parameter(record, 5),
                           parameter(record, 4), parameter(record, 3), parameter(record, 2),
                           parameter(record, 5), parameter(record, 4)};
    }

    return play_dib(hdc,
                    address + RECORD_HEAD +
                        2U * (stretch ? DIBSTRETCHBLT_PARAMETERS : DIBBITBLT_PARAMETERS),
                    &placed, true, DIB_RGB_COLORS, rop);
}

/* StretchDIBits' and SetDIBitsToDevice's own records: the DIB after their parameters. */
static BOOL play_dib_call(DWORD hdc, uint32_t address, const uint8_t *record, uint32_t words)
{
    bool stretch = get_u16(record, 4) == META_STRETCHDIB;
    uint32_t parameters = stretch ? STRETCHDIB_PARAMETERS : SETDIBTODEV_PARAMETERS;
    uint32_t info = address + RECORD_HEAD + 2U * parameters;
    int32_t height;

    if (words <= 3U + parameters) {
        return FALSE;
    }
    if (stretch) {
        Placed placed = {parameter(record, 10), parameter(record, 9), parameter(record, 8),
                         parameter(record, 7),  parameter(record, 6), parameter(record, 5),
                         parameter(record, 4),  parameter(record, 3)};

        return play_dib(hdc, info, &placed, false, get_u16(record, RECORD_HEAD + 4U),
                        get_u32(record, RECORD_HEAD));
    }

    uint32_t usage = get_u16(record, RECORD_HEAD);
    uint32_t bits = dib_bits(info, usage, &height);

    return bits != 0 &&
                   g32_SetDIBitsToDevice(hdc, parameter(record, 8), parameter(record, 7),
                                         (DWORD) parameter(record, 6), (DWORD) parameter(record, 5),
                                         parameter(record, 4), parameter(record, 3),
                                         (DWORD) parameter(record, 2), (DWORD) parameter(record, 1),
                                         (const void *) (uintptr_t) bits,
                                         (const void *) (uintptr_t) info, usage) != 0
               ? TRUE
               : FALSE;
}

/*
 * The table a metafile's objects are made into as it plays: the kernel's own
 * for PlayMetaFile and EnumMetaFile, the program's for PlayMetaFileRecord,
 * each slot the object's handle or 0.
 */
typedef struct HandleTable
{
    uint32_t *kernel;
    uint32_t address;
    uint32_t count;
} HandleTable;

static uint32_t table_get(const HandleTable *table, uint32_t index)
{
    uint32_t handle = 0;

    if (index >= table->count) {
        return 0;
    }
    if (table->kernel != NULL) {
        return table->kernel[index];
    }

    return process_copy_in(&handle, (const void *) (uintptr_t) (table->address + 4U * index),
                           sizeof(handle))
               ? handle
               : 0;
}

static bool table_set(const HandleTable *table, uint32_t index, uint32_t handle)
{
    if (index >= table->count) {
        return false;
    }
    if (table->kernel != NULL) {
        table->kernel[index] = handle;
        return true;
    }

    return process_copy_out((void *) (uintptr_t) (table->address + 4U * index), &handle,
                            sizeof(handle));
}

/* A new object goes into the lowest free slot, as the records numbered it; none free, it goes. */
static BOOL table_put(const HandleTable *table, uint32_t handle)
{
    for (uint32_t index = 0; handle != 0 && index < table->count; index++) {
        if (table_get(table, index) == 0) {
            return table_set(table, index, handle) ? TRUE : FALSE;
        }
    }
    if (handle != 0) {
        (void) g32_DeleteObject(handle);
    }

    return FALSE;
}

/* A record's LOGFONT16 made a font of the caller's. */
static BOOL play_font(uint32_t address, uint32_t words, const HandleTable *table)
{
    uint8_t small[FONT_RECORD_SIZE];
    uint8_t logfont[GUI_LOGFONT_SIZE];
    uint32_t length = 2U * (words - 3U);
    GuiCall call;

    memset(small, 0, sizeof(small));
    memset(logfont, 0, sizeof(logfont));
    if (length > sizeof(small)) {
        length = sizeof(small);
    }
    if (length < 18U ||
        !process_copy_in(small, (const void *) (uintptr_t) (address + RECORD_HEAD), length)) {
        return FALSE;
    }
    for (uint32_t field = 0; field < 5U; field++) {
        put_u32(logfont, 4U * field, (uint32_t) (int32_t) (int16_t) get_u16(small, 2U * field));
    }
    memcpy(logfont + 20U, small + 10U, 8U);
    memcpy(logfont + 28U, small + 18U, 31U);

    gui_gateway_enter(&call, GuiOpGdiObject);
    uint32_t made = gui_gdi_create_font(&user32_desktop()->gdi, call.context.pid, logfont);
    gui_gateway_leave(&call);

    return table_put(table, made);
}

/* A record's LOGPEN16 or solid, empty or hatched LOGBRUSH16 made an object of the caller's. */
static BOOL play_pen_or_brush(const uint8_t *record, bool pen, const HandleTable *table)
{
    GuiCall call;
    uint32_t made = 0;
    uint32_t style = get_u16(record, RECORD_HEAD);

    gui_gateway_enter(&call, GuiOpGdiObject);
    if (pen) {
        made = gui_gdi_create_pen(&user32_desktop()->gdi, call.context.pid, style != PS_NULL_STYLE,
                                  get_u16(record, RECORD_HEAD + 2U),
                                  gdi32_kept_color(get_u32(record, RECORD_HEAD + 6U)));
    } else if (style == BRUSH_STYLE_SOLID) {
        made = gui_gdi_create_brush(&user32_desktop()->gdi, call.context.pid,
                                    gdi32_kept_color(get_u32(record, RECORD_HEAD + 2U)));
    } else if (style == BRUSH_STYLE_NULL) {
        made = gui_gdi_stock(GUI_STOCK_NULL_BRUSH);
    } else if (style == BRUSH_STYLE_HATCHED) {
        made = gui_gdi_create_hatch_brush(&user32_desktop()->gdi, call.context.pid,
                                          get_u16(record, RECORD_HEAD + 6U),
                                          gdi32_kept_color(get_u32(record, RECORD_HEAD + 2U)));
    }
    gui_gateway_leave(&call);

    return table_put(table, made);
}

/* A record's text, at its own address, drawn as ExtTextOutA draws, its advances made 32 bits. */
static BOOL play_text(DWORD hdc, uint32_t address, uint32_t words, bool extended)
{
    uint8_t head[16];
    uint32_t length = 2U * (words - 3U);
    uint32_t parameters = address + RECORD_HEAD;
    RECT rect = {0, 0, 0, 0};
    uint32_t count;
    uint32_t options = 0;
    uint32_t string;
    LONG x;
    LONG y;
    bool has_rect = false;
    bool has_dx = false;

    memset(head, 0, sizeof(head));
    if (!process_copy_in(head, (const void *) (uintptr_t) parameters,
                         length < sizeof(head) ? length : sizeof(head))) {
        return FALSE;
    }
    if (extended) {
        y = (int16_t) get_u16(head, 0);
        x = (int16_t) get_u16(head, 2);
        count = get_u16(head, 4);
        options = get_u16(head, 6);
        has_rect = (options & (ETO_OPAQUE | ETO_CLIPPED)) != 0;
        if (has_rect) {
            rect = (RECT) {(int16_t) get_u16(head, 8), (int16_t) get_u16(head, 10),
                           (int16_t) get_u16(head, 12), (int16_t) get_u16(head, 14)};
        }
        string = parameters + (has_rect ? 16U : 8U);
        has_dx = (string - parameters) + ((count + 1U) & ~1U) + 2U * count <= length;
    } else {
        uint8_t place[4];

        count = get_u16(head, 0);
        string = parameters + 2U;
        if (2U + ((count + 1U) & ~1U) + 4U > length ||
            !process_copy_in(place, (const void *) (uintptr_t) (string + ((count + 1U) & ~1U)),
                             sizeof(place))) {
            return FALSE;
        }
        y = (int16_t) get_u16(place, 0);
        x = (int16_t) get_u16(place, 2);
    }
    if (count > TEXT_RECORD_MOST || (string - parameters) + count > length) {
        return FALSE;
    }
    for (uint32_t index = 0; has_dx && index < count; index++) {
        uint8_t word[2];

        if (!process_copy_in(
                word, (const void *) (uintptr_t) (string + ((count + 1U) & ~1U) + 2U * index),
                sizeof(word))) {
            return FALSE;
        }
        text_advances[index] = (int16_t) get_u16(word, 0);
    }

    return gdi32_text_out_from(hdc, x, y, options, has_rect ? &rect : NULL, string, count,
                               has_dx ? text_advances : NULL);
}

/*
 * The shapes and lines, whose parameters are the call's own from the last to
 * the first; FALSE for another record too.
 */
static BOOL play_shape(DWORD hdc, uint32_t address, const uint8_t *record, uint32_t words)
{
    uint32_t points = address + RECORD_HEAD + 2U;
    uint32_t count = get_u16(record, RECORD_HEAD);
    /* The bytes after the first parameter, which a polygon's points are in. */
    uint32_t room = words > 4U ? 2U * (words - 4U) : 0;

    switch (get_u16(record, 4)) {
    case META_LINETO:
        return g32_LineTo(hdc, parameter(record, 1), parameter(record, 0));
    case META_MOVETO:
        return g32_MoveToEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_RECTANGLE:
        return g32_Rectangle(hdc, parameter(record, 3), parameter(record, 2), parameter(record, 1),
                             parameter(record, 0));
    case META_ELLIPSE:
        return g32_Ellipse(hdc, parameter(record, 3), parameter(record, 2), parameter(record, 1),
                           parameter(record, 0));
    case META_ROUNDRECT:
        return g32_RoundRect(hdc, parameter(record, 5), parameter(record, 4), parameter(record, 3),
                             parameter(record, 2), parameter(record, 1), parameter(record, 0));
    case META_ARC:
        return g32_Arc(hdc, parameter(record, 7), parameter(record, 6), parameter(record, 5),
                       parameter(record, 4), parameter(record, 3), parameter(record, 2),
                       parameter(record, 1), parameter(record, 0));
    case META_PIE:
        return g32_Pie(hdc, parameter(record, 7), parameter(record, 6), parameter(record, 5),
                       parameter(record, 4), parameter(record, 3), parameter(record, 2),
                       parameter(record, 1), parameter(record, 0));
    case META_POLYGON:
    case META_POLYLINE:
        return gdi32_play_points(hdc, get_u16(record, 4) == META_POLYGON, points - 2U, 1, points,
                                 room);
    case META_POLYPOLYGON:
        return 2U * count <= room ? gdi32_play_points(hdc, true, points, count, points + 2U * count,
                                                      room - 2U * count)
                                  : FALSE;
    case META_SETPIXEL:
        (void) g32_SetPixel(hdc, parameter(record, 3), parameter(record, 2),
                            get_u32(record, RECORD_HEAD));
        return TRUE;
    case META_FLOODFILL:
        return g32_ExtFloodFill(hdc, parameter(record, 3), parameter(record, 2),
                                get_u32(record, RECORD_HEAD), FLOODFILLBORDER);
    case META_EXTFLOODFILL:
        return g32_ExtFloodFill(hdc, parameter(record, 4), parameter(record, 3),
                                get_u32(record, RECORD_HEAD + 2U), count);
    default:
        return FALSE;
    }
}

/* The palettes and the brush with a picture, whose bytes are what their calls take. */
static BOOL play_made(DWORD hdc, uint32_t address, const uint8_t *record, const HandleTable *table)
{
    switch (get_u16(record, 4)) {
    case META_CREATEPALETTE:
        return table_put(table,
                         g32_CreatePalette((const void *) (uintptr_t) (address + RECORD_HEAD)));
    case META_SELECTPALETTE: {
        uint32_t palette = table_get(table, get_u16(record, RECORD_HEAD));

        return palette != 0 && g32_SelectPalette(hdc, palette, FALSE) != 0 ? TRUE : FALSE;
    }
    case META_REALIZEPALETTE:
        return g32_RealizePalette(hdc) != GDI_ERROR ? TRUE : FALSE;
    case META_DIBCREATEPATTERNBRUSH:
        return table_put(table, g32_CreateDIBPatternBrushPt(
                                    (const void *) (uintptr_t) (address + RECORD_HEAD + 4U),
                                    get_u16(record, RECORD_HEAD + 2U)));
    default:
        /*
         * A region or a brush with a device's bitmap, not made here: the
         * objects after it are numbered from its place on, which so is taken.
         */
        (void) table_put(table, gui_gdi_stock(GUI_STOCK_NULL_BRUSH));
        return FALSE;
    }
}

/* The record at @p address played on @p hdc: FALSE for one not known here, or broken. */
static BOOL play(DWORD hdc, uint32_t address, const HandleTable *table)
{
    uint8_t record[RECORD_HEAD + 2U * RECORD_MOST_PARAMETERS];

    memset(record, 0, sizeof(record));
    if (!process_copy_in(record, (const void *) (uintptr_t) address, RECORD_HEAD)) {
        return FALSE;
    }

    uint32_t words = get_u32(record, 0);
    uint32_t count = words > 3U ? words - 3U : 0;

    if (words < 3U) {
        return FALSE;
    }
    if (count > RECORD_MOST_PARAMETERS) {
        count = RECORD_MOST_PARAMETERS;
    }
    if (!process_copy_in(record + RECORD_HEAD, (const void *) (uintptr_t) (address + RECORD_HEAD),
                         2U * count)) {
        return FALSE;
    }

    DWORD rop = get_u16(record, RECORD_HEAD) | (get_u16(record, RECORD_HEAD + 2U) << 16);

    switch (get_u16(record, 4)) {
    case META_SETMAPMODE:
        return g32_SetMapMode(hdc, parameter(record, 0)) != 0 ? TRUE : FALSE;
    case META_SETWINDOWORG:
        return g32_SetWindowOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETWINDOWEXT:
        return g32_SetWindowExtEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETVIEWPORTORG:
        return g32_SetViewportOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SETVIEWPORTEXT:
        return g32_SetViewportExtEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_PATBLT:
        return g32_PatBlt(hdc, parameter(record, 5), parameter(record, 4), parameter(record, 3),
                          parameter(record, 2), rop);
    case META_DIBBITBLT:
        if (words == DIBBITBLT_BARE_WORDS) {
            return g32_PatBlt(hdc, parameter(record, 8), parameter(record, 7), parameter(record, 6),
                              parameter(record, 5), rop);
        }
        return words > DIBBITBLT_BARE_WORDS ? play_blt(hdc, address, record, false, rop) : FALSE;
    case META_DIBSTRETCHBLT:
        if (words == DIBSTRETCHBLT_BARE_WORDS) {
            return g32_PatBlt(hdc, parameter(record, 10), parameter(record, 9),
                              parameter(record, 8), parameter(record, 7), rop);
        }
        return words > DIBSTRETCHBLT_BARE_WORDS ? play_blt(hdc, address, record, true, rop) : FALSE;
    case META_SETBKMODE:
        (void) g32_SetBkMode(hdc, parameter(record, 0));
        return TRUE;
    case META_SETBKCOLOR:
        (void) g32_SetBkColor(hdc, get_u32(record, RECORD_HEAD));
        return TRUE;
    case META_SETTEXTCOLOR:
        (void) g32_SetTextColor(hdc, get_u32(record, RECORD_HEAD));
        return TRUE;
    case META_SETTEXTALIGN:
        (void) g32_SetTextAlign(hdc, get_u16(record, RECORD_HEAD));
        return TRUE;
    case META_SAVEDC:
        return g32_SaveDC(hdc) != 0 ? TRUE : FALSE;
    case META_RESTOREDC:
        return g32_RestoreDC(hdc, parameter(record, 0));
    case META_INTERSECTCLIPRECT:
        return g32_IntersectClipRect(hdc, parameter(record, 3), parameter(record, 2),
                                     parameter(record, 1), parameter(record, 0)) != 0
                   ? TRUE
                   : FALSE;
    case META_EXCLUDECLIPRECT:
        return g32_ExcludeClipRect(hdc, parameter(record, 3), parameter(record, 2),
                                   parameter(record, 1), parameter(record, 0)) != 0
                   ? TRUE
                   : FALSE;
    case META_SCALEWINDOWEXT:
        return g32_ScaleWindowExtEx(hdc, parameter(record, 3), parameter(record, 2),
                                    parameter(record, 1), parameter(record, 0), NULL);
    case META_CREATEFONTINDIRECT:
        return play_font(address, words, table);
    case META_CREATEPENINDIRECT:
        return play_pen_or_brush(record, true, table);
    case META_CREATEBRUSHINDIRECT:
        return play_pen_or_brush(record, false, table);
    case META_SELECTOBJECT: {
        uint32_t object = table_get(table, get_u16(record, RECORD_HEAD));

        return object != 0 && g32_SelectObject(hdc, object) != 0 ? TRUE : FALSE;
    }
    case META_DELETEOBJECT: {
        uint32_t slot = get_u16(record, RECORD_HEAD);
        uint32_t object = table_get(table, slot);

        if (object != 0) {
            (void) g32_DeleteObject(object);
            (void) table_set(table, slot, 0);
        }
        return TRUE;
    }
    case META_TEXTOUT:
        return play_text(hdc, address, words, false);
    case META_EXTTEXTOUT:
        return play_text(hdc, address, words, true);
    case META_SETROP2:
        return g32_SetROP2(hdc, parameter(record, 0)) != 0 ? TRUE : FALSE;
    case META_SETPOLYFILLMODE:
        return g32_SetPolyFillMode(hdc, parameter(record, 0)) != 0 ? TRUE : FALSE;
    case META_SETSTRETCHBLTMODE:
        return g32_SetStretchBltMode(hdc, parameter(record, 0)) != 0 ? TRUE : FALSE;
    case META_SETTEXTCHAREXTRA:
        (void) g32_SetTextCharacterExtra(hdc, parameter(record, 0));
        return TRUE;
    case META_SETTEXTJUSTIFICATION:
        return g32_SetTextJustification(hdc, parameter(record, 1), parameter(record, 0));
    case META_OFFSETWINDOWORG:
        return g32_OffsetWindowOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_OFFSETVIEWPORTORG:
        return g32_OffsetViewportOrgEx(hdc, parameter(record, 1), parameter(record, 0), NULL);
    case META_SCALEVIEWPORTEXT:
        return g32_ScaleViewportExtEx(hdc, parameter(record, 3), parameter(record, 2),
                                      parameter(record, 1), parameter(record, 0), NULL);
    case META_OFFSETCLIPRGN:
        return g32_OffsetClipRgn(hdc, parameter(record, 1), parameter(record, 0)) != 0 ? TRUE
                                                                                       : FALSE;
    /* Hints, and what is for a printer or for the program that reads the file. */
    case META_SETMAPPERFLAGS:
    case META_SETRELABS:
    case META_ESCAPE:
        return TRUE;
    case META_STRETCHDIB:
    case META_SETDIBTODEV:
        return play_dib_call(hdc, address, record, words);
    case META_CREATEPALETTE:
    case META_SELECTPALETTE:
    case META_REALIZEPALETTE:
    case META_DIBCREATEPATTERNBRUSH:
    case META_CREATEPATTERNBRUSH:
    case META_CREATEREGION:
        return play_made(hdc, address, record, table);
    default:
        return play_shape(hdc, address, record, words);
    }
}

/* The record's size in words at @p offset of a locked block; 0 for the end or a broken one. */
static uint32_t record_at(uint32_t pointer, uint32_t offset, uint32_t size)
{
    uint8_t head[RECORD_HEAD];

    if (offset + RECORD_HEAD > size ||
        !process_copy_in(head, (const void *) (uintptr_t) (pointer + offset), RECORD_HEAD)) {
        return 0;
    }

    uint32_t words = get_u32(head, 0);

    if (get_u16(head, 4) == META_EOF || words < 3U || words > (size - offset) / 2U) {
        return 0;
    }

    return words;
}

/* The header's mtNoObjects, the slots a metafile's table needs, at most those kept here. */
static uint32_t objects_of(uint32_t pointer)
{
    uint8_t header[HEADER_SIZE];
    uint32_t count;

    if (!process_copy_in(header, (const void *) (uintptr_t) pointer, sizeof(header))) {
        return 0;
    }
    count = get_u16(header, 10);

    return count < METAFILE_SLOTS ? count : METAFILE_SLOTS;
}

/*
 * The DC's font, pen and brush before a metafile plays, which it gets back after (Wine's way).
 *
 * From Wine's PlayMetaFile (gdi32/metafile.c), changed December 2026.
 */
static void keep_selected(DWORD hdc, uint32_t kept[3])
{
    kept[0] = g32_GetCurrentObject(hdc, OBJ_FONT_TYPE);
    kept[1] = g32_GetCurrentObject(hdc, OBJ_PEN_TYPE);
    kept[2] = g32_GetCurrentObject(hdc, OBJ_BRUSH_TYPE);
}

/*
 * Those selected again, then the objects the metafile made and left deleted
 * (PROVISIONAL: Q100META).
 *
 * From Wine's PlayMetaFile (gdi32/metafile.c), changed December 2026.
 */
static void put_back(DWORD hdc, const uint32_t kept[3], const HandleTable *table)
{
    for (uint32_t index = 0; index < 3U; index++) {
        if (kept[index] != 0) {
            (void) g32_SelectObject(hdc, kept[index]);
        }
    }
    for (uint32_t index = 0; index < table->count; index++) {
        uint32_t object = table_get(table, index);

        if (object != 0) {
            (void) g32_DeleteObject(object);
            (void) table_set(table, index, 0);
        }
    }
}

/*
 * Each record in turn, a record not known here passed over, as Wine plays
 * them (PROVISIONAL), the objects the records make held in a table of the
 * header's size. The target may be any DC of the caller's, a metafile DC
 * included: it records what it keeps, and a blt's DIB, played through
 * StretchDIBits, ends the program there as any call it does not record.
 *
 * From Wine's PlayMetaFile (gdi32/metafile.c), changed December 2026.
 */
BOOL WINAPI g32_PlayMetaFile(DWORD hdc, DWORD hmf)
{
    GuiCall call;
    uint32_t pointer = 0;
    bool locked = false;

    gui_gateway_enter(&call, GuiOpDraw);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    GlobalMemory *global = process_global_memory();
    bool target =
        (dc != NULL && dc->owner_pid == call.context.pid) || metafile_dc_of(&call, hdc) != NULL;
    GuiGdiMetafileInfo records = {0, 0, 0, 0};

    if (meta == NULL || global == NULL || !target ||
        global_lock(global, meta->metafile.block, &pointer) != GlobalOk || pointer == 0) {
        gui_gateway_leave(&call);
        return FALSE;
    }
    records = meta->metafile;

    gui_gateway_leave(&call);

    uint32_t objects[METAFILE_SLOTS];
    HandleTable table = {objects, 0, objects_of(pointer)};
    uint32_t kept[3];
    uint32_t words;

    memset(objects, 0, sizeof(objects));
    keep_selected(hdc, kept);
    for (uint32_t offset = HEADER_SIZE; (words = record_at(pointer, offset, records.size)) != 0;
         offset += 2U * words) {
        (void) play(hdc, pointer + offset, &table);
    }
    put_back(hdc, kept, &table);
    (void) global_unlock(global, records.block, &locked);

    return TRUE;
}

/*
 * The callback gets each record but the last, in the metafile's own memory,
 * with the handle table its objects fill, the header's mtNoObjects slots,
 * which PlayMetaFileRecord makes objects into; what the callback leaves in
 * it is kept for the next record, and what is left at the end deleted, as
 * PlayMetaFile does. A 0 from it stops the walk and answers FALSE; so does
 * deleting the metafile inside it (PROVISIONAL).
 */
BOOL WINAPI g32_EnumMetaFile(DWORD hdc, DWORD hmf, DWORD lpMetaFunc, LONG lParam)
{
    uint32_t objects[METAFILE_SLOTS];
    GuiCall call;
    uint32_t pointer = 0;
    bool locked = false;
    BOOL answer = TRUE;

    gui_gateway_enter(&call, GuiOpMetafile);

    const GuiGdiObject *meta = metafile_of(&call, hmf);
    GlobalMemory *global = process_global_memory();

    if (meta == NULL || global == NULL ||
        global_lock(global, meta->metafile.block, &pointer) != GlobalOk || pointer == 0) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    GuiGdiMetafileInfo records = meta->metafile;
    HandleTable table = {objects, 0, objects_of(pointer)};
    uint32_t size = table.count != 0 ? 4U * table.count : 4U;
    bool kept = true;
    uint32_t words;

    memset(objects, 0, sizeof(objects));
    for (uint32_t offset = HEADER_SIZE;
         kept && answer && (words = record_at(pointer, offset, records.size)) != 0;
         offset += 2U * words) {
        uint32_t arguments[5] = {hdc, 0, pointer + offset, table.count, (uint32_t) lParam};
        uint32_t address = process_call_user_payload_address(size);
        uint32_t result = 0;

        if (!gui_gateway_call_procedure_with(&call, lpMetaFunc, arguments, 5, objects, size, 1,
                                             &result)) {
            process_abort("metafile enumeration depth");
        }
        (void) process_copy_in(objects, (const void *) (uintptr_t) address, 4U * table.count);
        meta = metafile_of(&call, hmf);
        kept = meta != NULL && meta->metafile.block == records.block;
        answer = result != 0 && kept ? TRUE : FALSE;
    }
    if (kept) {
        (void) global_unlock(global, records.block, &locked);
    }

    gui_gateway_leave(&call);

    for (uint32_t index = 0; index < table.count; index++) {
        if (objects[index] != 0) {
            (void) g32_DeleteObject(objects[index]);
        }
    }

    return answer;
}

/* The program's own table holds the objects the records make and select. */
BOOL WINAPI g32_PlayMetaFileRecord(DWORD hdc, void *lpHandletable, const void *lpMetaRecord,
                                   DWORD nHandles)
{
    HandleTable table = {NULL, (uint32_t) (uintptr_t) lpHandletable,
                         lpHandletable != NULL ? nHandles : 0U};

    return play(hdc, (uint32_t) (uintptr_t) lpMetaRecord, &table);
}
