/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_gdi.h"

#include <stddef.h>

#include "bitmap.h"
#include "gui_paint.h"

#define GDI_BASE 0x0600U
#define GDI_TAG 3U
#define GDI_INDEX_SHIFT 2U
#define GDI_GENERATION_SHIFT 16U
#define GDI_LOW_MASK 0xFFFFU

/*
 * Q06METR and Q14GDI: the stock brushes' and pens' colours. The pens are of
 * width 0 and NULL_PEN is white, as a metafile keeps them (Q100META selstock).
 */
static const GuiGdiObject stock[GUI_STOCK_COUNT] = {
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_WHITE_BRUSH),
     .kind = GuiGdiBrush,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0xFF, 0xFF, 0xFF)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_LTGRAY_BRUSH),
     .kind = GuiGdiBrush,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0xC0, 0xC0, 0xC0)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_GRAY_BRUSH),
     .kind = GuiGdiBrush,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x80, 0x80, 0x80)},
    /* Solid, as at 24 bits (Q14GDI, r_dkgray); the old 256-colour screen dithered it. */
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_DKGRAY_BRUSH),
     .kind = GuiGdiBrush,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x40, 0x40, 0x40)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_BLACK_BRUSH),
     .kind = GuiGdiBrush,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_NULL_BRUSH),
     .kind = GuiGdiBrush,
     .visible = false,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_WHITE_PEN),
     .kind = GuiGdiPen,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0xFF, 0xFF, 0xFF)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_BLACK_PEN),
     .kind = GuiGdiPen,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = GUI_STOCK_HANDLE(GUI_STOCK_NULL_PEN),
     .kind = GuiGdiPen,
     .visible = false,
     .width = 0,
     .color = GFX_RGB(0xFF, 0xFF, 0xFF)},
    /* Then 9 to 17 (Q07HANDL): the fonts' handles are Windows 95's, from another range. */
    {.handle = GUI_STOCK_HANDLE(9U),
     .kind = GuiGdiOther,
     .visible = false,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x088U,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x08CU,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x090U,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x094U,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x098U,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = GUI_STOCK_HANDLE(10U), .kind = GuiGdiPalette, .colors = GUI_PALETTE_STATIC},
    {.handle = 0x09CU,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
    {.handle = 0x110U,
     .kind = GuiGdiFont,
     .visible = true,
     .width = 0,
     .color = GFX_RGB(0x00, 0x00, 0x00)},
};

/*
 * The stock fonts' LOGFONTAs, as GetObjectA read them on Windows 95
 * (Q35FONT stocklf), and what each is drawn with: its own LOGFONTA, but for
 * DEVICE_DEFAULT_FONT, which names no face and was drawn as Courier 16
 * (stocktm).
 */
typedef struct StockFont
{
    uint32_t index;
    int32_t height;
    int32_t width;
    int32_t weight;
    uint8_t charset;
    uint8_t pitch_and_family;
    const char *face;
    const char *drawn_face;
    int32_t drawn_height;
} StockFont;

#define FW_NORMAL 400
#define FW_BOLD 700
#define ANSI_CHARSET 0U
#define OEM_CHARSET 255U

static const StockFont stock_fonts[] = {
    {GUI_STOCK_OEM_FIXED_FONT, 12, 8, 0, OEM_CHARSET, 0x01, "Terminal", NULL, 0},
    {GUI_STOCK_ANSI_FIXED_FONT, 12, 9, 0, ANSI_CHARSET, 0x01, "Courier", NULL, 0},
    {GUI_STOCK_ANSI_VAR_FONT, 12, 9, 0, ANSI_CHARSET, 0x02, "MS Sans Serif", NULL, 0},
    {GUI_STOCK_SYSTEM_FONT, 16, 7, FW_BOLD, ANSI_CHARSET, 0x22, "System", NULL, 0},
    {GUI_STOCK_DEVICE_DEFAULT_FONT, 0, 0, 0, ANSI_CHARSET, 0x01, "", "Courier", 16},
    {GUI_STOCK_SYSTEM_FIXED_FONT, 15, 8, FW_NORMAL, ANSI_CHARSET, 0x31, "Fixedsys", NULL, 0},
    {GUI_STOCK_DEFAULT_GUI_FONT, -11, 0, FW_NORMAL, ANSI_CHARSET, 0x00, "MS Sans Serif", NULL, 0},
};

#define PS_SOLID 0U
#define PS_NULL 5U
#define HATCH_STYLES 6U
#define BITMAP_INFO_HEADER_SIZE 40U
#define GUI_BI_BITFIELDS 3U

/*
 * The default palette's colours: the eight dark VGA ones, the four Windows
 * adds, then the eight light ones (Q34BMP palcol: index 8 is 0xC0DCC0; the
 * halftone palette's CRC on a screen with no palette is these twenty).
 */
static const GfxColor default_palette[GUI_PALETTE_STATIC] = {
    GFX_RGB(0, 0, 0),       GFX_RGB(128, 0, 0),     GFX_RGB(0, 128, 0),     GFX_RGB(128, 128, 0),
    GFX_RGB(0, 0, 128),     GFX_RGB(128, 0, 128),   GFX_RGB(0, 128, 128),   GFX_RGB(192, 192, 192),
    GFX_RGB(192, 220, 192), GFX_RGB(166, 202, 240), GFX_RGB(255, 251, 240), GFX_RGB(160, 160, 164),
    GFX_RGB(128, 128, 128), GFX_RGB(255, 0, 0),     GFX_RGB(0, 255, 0),     GFX_RGB(255, 255, 0),
    GFX_RGB(0, 0, 255),     GFX_RGB(255, 0, 255),   GFX_RGB(0, 255, 255),   GFX_RGB(255, 255, 255),
};

/* The memory DCs' own bitmap. */
static const GuiGdiObject default_bitmap = {
    .handle = GUI_DEFAULT_BITMAP,
    .kind = GuiGdiBitmap,
    .visible = true,
    .bitmap = {.width = 1, .height = 1, .planes = 1, .bits = 1},
};

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << GDI_GENERATION_SHIFT) |
           (GDI_BASE + (ref.index << GDI_INDEX_SHIFT) + GDI_TAG);
}

static bool ref_of(uint32_t handle, ObjectPoolRef *ref)
{
    uint32_t low = handle & GDI_LOW_MASK;

    if (low < GDI_BASE || (low & ((1U << GDI_INDEX_SHIFT) - 1)) != GDI_TAG) {
        return false;
    }

    ref->index = (low - GDI_BASE) >> GDI_INDEX_SHIFT;
    ref->generation = handle >> GDI_GENERATION_SHIFT;

    return ref->index < GUI_GDI_CAPACITY;
}

_Static_assert(GUI_HALFTONE_BRUSH == GUI_SYSTEM_BRUSH(GUI_SYSTEM_COLORS),
               "the halftone brush comes just after the system colours' brushes");

static bool is_system_brush(uint32_t handle)
{
    return handle >= GUI_SYSTEM_BRUSH_BASE && handle < GUI_SYSTEM_BRUSH(GUI_SYSTEM_COLORS) &&
           (handle - GUI_SYSTEM_BRUSH_BASE) % 4U == 0;
}

/* A stock object or a system colour's brush: nobody's, and never deleted. */
static bool fixed_of(uint32_t handle, GuiGdiObject *object_out)
{
    for (uint32_t index = 0; index < GUI_STOCK_COUNT; index++) {
        if (stock[index].handle == handle) {
            *object_out = stock[index];
            return true;
        }
    }

    if (is_system_brush(handle)) {
        GuiGdiObject brush = {.handle = handle,
                              .kind = GuiGdiBrush,
                              .visible = true,
                              .color = gui_system_color((handle - GUI_SYSTEM_BRUSH_BASE) / 4U)};

        *object_out = brush;
        return true;
    }
    /*
     * The halftone brush is one object for everybody, realized once at the
     * screen's corner and never again here: a program that lays it with PatBlt
     * gets its checkerboard where the screen has it, whatever its DC's origin
     * (Q51CCD lv_strip: COMCTL32's dotted grid lines in a list view whose
     * client starts at an odd place). The scroll bars lay it from their own
     * DC's origin (Q32SBAR); that a program's use after a scroll bar's then
     * follows that scroll bar is not modelled (PROVISIONAL).
     */
    if (handle == GUI_HALFTONE_BRUSH) {
        GuiGdiObject brush = {.handle = handle,
                              .kind = GuiGdiBrush,
                              .visible = true,
                              .pattern = true,
                              .realized = true};

        brush.style = GUI_BS_PATTERN;
        *object_out = brush;
        return true;
    }
    if (handle == GUI_DEFAULT_BITMAP) {
        *object_out = default_bitmap;
        return true;
    }

    return false;
}

/*
 * Every Windows 95 GDI handle is 16 bits, and programs keep them so:
 * TASKMAN answers WM_CTLCOLORLISTBOX with its brush cut to a word. A handle
 * whose high word is 0 therefore names its slot's live object, whatever the
 * slot's generation (PROVISIONAL); a full handle names its object only at
 * its own generation, so a stale one names nothing (ADR-091).
 */
static bool live_ref(const GuiGdiObjects *objects, uint32_t handle, ObjectPoolRef *ref)
{
    if (!ref_of(handle, ref)) {
        return false;
    }
    if ((handle >> GDI_GENERATION_SHIFT) == 0 && objects->pool.slots[ref->index].used) {
        ref->generation = objects->pool.slots[ref->index].generation;
    }

    return true;
}

static GuiGdiObject *created_of(const GuiGdiObjects *objects, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!live_ref(objects, handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&objects->pool, ref, OBJECT_POOL_ANY, OBJECT_POOL_ANY);
}

static uint32_t pool_type(gui_gdi_kind_t kind)
{
    switch (kind) {
    case GuiGdiPen:
        return GUI_OBJECT_PEN;
    case GuiGdiBitmap:
        return GUI_OBJECT_BITMAP;
    case GuiGdiPalette:
        return GUI_OBJECT_PALETTE;
    case GuiGdiFont:
        return GUI_OBJECT_FONT;
    case GuiGdiRegion:
        return GUI_OBJECT_REGION;
    case GuiGdiMetafileDc:
        return GUI_OBJECT_METADC;
    case GuiGdiMetafile:
        return GUI_OBJECT_METAFILE;
    default:
        return GUI_OBJECT_BRUSH;
    }
}

void gui_gdi_init(GuiGdiObjects *objects)
{
    object_pool_init(&objects->pool, objects->slots, objects->storage, sizeof(GuiGdiObject),
                     GUI_GDI_CAPACITY);
}

uint32_t gui_gdi_stock(uint32_t index)
{
    return index < GUI_STOCK_COUNT ? stock[index].handle : 0;
}

uint32_t gui_gdi_system_brush(uint32_t index)
{
    return index < GUI_SYSTEM_COLORS ? GUI_SYSTEM_BRUSH(index) : 0;
}

bool gui_gdi_find(const GuiGdiObjects *objects, uint32_t handle, GuiGdiObject *object_out)
{
    if (fixed_of(handle, object_out)) {
        return true;
    }

    const GuiGdiObject *object = created_of(objects, handle);

    if (object == NULL) {
        return false;
    }

    *object_out = *object;

    return true;
}

GuiGdiObject *gui_gdi_get(GuiGdiObjects *objects, uint32_t handle)
{
    return created_of(objects, handle);
}

GuiGdiObject *gui_gdi_get_owned(GuiGdiObjects *objects, uint32_t handle, gui_gdi_kind_t kind,
                                uint32_t owner_pid)
{
    ObjectPoolRef ref;

    if (!live_ref(objects, handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&objects->pool, ref, pool_type(kind), owner_pid);
}

static uint32_t create(GuiGdiObjects *objects, uint32_t owner_pid, const GuiGdiObject *model)
{
    ObjectPoolRef ref;
    GuiGdiObject *object =
        object_pool_alloc(&objects->pool, pool_type(model->kind), owner_pid, &ref);

    if (object == NULL) {
        return 0;
    }

    *object = *model;
    object->handle = handle_of(ref);

    return object->handle;
}

uint32_t gui_gdi_create_pen(GuiGdiObjects *objects, uint32_t owner_pid, bool visible,
                            uint32_t width, GfxColor color)
{
    GuiGdiObject model = {.kind = GuiGdiPen, .visible = visible, .width = width, .color = color};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_brush(GuiGdiObjects *objects, uint32_t owner_pid, GfxColor color)
{
    /* Only black was measured to come back as a stock object (PROVISIONAL for the rest). */
    if (color == stock[GUI_STOCK_BLACK_BRUSH].color) {
        return stock[GUI_STOCK_BLACK_BRUSH].handle;
    }

    GuiGdiObject model = {.kind = GuiGdiBrush, .visible = true, .color = color};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_hatch_brush(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t style,
                                    GfxColor color)
{
    if (style >= HATCH_STYLES) {
        return 0;
    }

    return gui_gdi_create_styled_brush(objects, owner_pid, GUI_BS_HATCHED, color, style);
}

uint32_t gui_gdi_create_styled_brush(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t style,
                                     GfxColor color, uint32_t hatch)
{
    GuiGdiObject model = {.kind = GuiGdiBrush, .visible = style != GUI_BS_NULL, .color = color};

    model.style = style;
    model.hatch = hatch;

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_pattern_brush(GuiGdiObjects *objects, uint32_t owner_pid,
                                      uint32_t bitmap_copy, uint32_t style)
{
    GuiGdiObject model = {.kind = GuiGdiBrush, .visible = true};

    model.style = style;
    model.pattern_bitmap = bitmap_copy;

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_bitmap(GuiGdiObjects *objects, uint32_t owner_pid,
                               const GuiGdiBitmapInfo *bitmap)
{
    GuiGdiObject model = {.kind = GuiGdiBitmap, .visible = true};

    model.bitmap = *bitmap;

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_palette(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t colors)
{
    GuiGdiObject model = {.kind = GuiGdiPalette, .visible = true};

    model.colors = colors;

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_region(GuiGdiObjects *objects, uint32_t owner_pid, uint32_t region)
{
    GuiGdiObject model = {.kind = GuiGdiRegion, .visible = true, .region = region};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_metafile(GuiGdiObjects *objects, uint32_t owner_pid, bool closed,
                                 GuiGdiMetafileInfo records)
{
    GuiGdiObject model = {
        .kind = closed ? GuiGdiMetafile : GuiGdiMetafileDc, .visible = true, .metafile = records};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_font(GuiGdiObjects *objects, uint32_t owner_pid,
                             const uint8_t logfont[GUI_LOGFONT_SIZE])
{
    GuiGdiObject model = {.kind = GuiGdiFont, .visible = true};

    for (uint32_t index = 0; index < GUI_LOGFONT_SIZE; index++) {
        model.logfont[index] = logfont[index];
    }

    return create(objects, owner_pid, &model);
}

static const StockFont *stock_font(uint32_t handle)
{
    for (uint32_t index = 0; index < sizeof(stock_fonts) / sizeof(stock_fonts[0]); index++) {
        if (gui_gdi_stock(stock_fonts[index].index) == handle) {
            return &stock_fonts[index];
        }
    }

    return NULL;
}

static int32_t get_s32(const uint8_t *in, uint32_t offset)
{
    return (int32_t) ((uint32_t) in[offset] | ((uint32_t) in[offset + 1] << 8) |
                      ((uint32_t) in[offset + 2] << 16) | ((uint32_t) in[offset + 3] << 24));
}

static void put_s32(uint8_t *out, uint32_t offset, int32_t value)
{
    for (uint32_t index = 0; index < 4; index++) {
        out[offset + index] = (uint8_t) ((uint32_t) value >> (8U * index));
    }
}

/* A stock font's LOGFONTA, every field not listed left 0. */
static void stock_logfont(const StockFont *font, uint8_t out[GUI_LOGFONT_SIZE])
{
    for (uint32_t index = 0; index < GUI_LOGFONT_SIZE; index++) {
        out[index] = 0;
    }
    put_s32(out, 0, font->height);
    put_s32(out, 4, font->width);
    put_s32(out, 16, font->weight);
    out[23] = font->charset;
    out[27] = font->pitch_and_family;
    for (uint32_t at = 0; font->face[at] != '\0' && at + 1 < GUI_LOGFONT_FACE_SIZE; at++) {
        out[28 + at] = (uint8_t) font->face[at];
    }
}

void gui_gdi_request_of(const uint8_t logfont[GUI_LOGFONT_SIZE], GuiFontRequest *request_out)
{
    request_out->height = get_s32(logfont, 0);
    request_out->width = get_s32(logfont, 4);
    request_out->weight = get_s32(logfont, 16);
    request_out->italic = logfont[20] != 0;
    request_out->underline = logfont[21] != 0;
    request_out->strike_out = logfont[22] != 0;
    request_out->charset = logfont[23];
    request_out->pitch_and_family = logfont[27];
    for (uint32_t at = 0; at < GUI_FONT_FACE_SIZE; at++) {
        request_out->face[at] = at + 1 < GUI_FONT_FACE_SIZE ? (char) logfont[28 + at] : '\0';
    }
}

bool gui_gdi_is_stock_font(uint32_t handle)
{
    return stock_font(handle) != NULL;
}

bool gui_gdi_font_request(const GuiGdiObjects *objects, uint32_t handle,
                          GuiFontRequest *request_out)
{
    const StockFont *stock = stock_font(handle);
    uint8_t logfont[GUI_LOGFONT_SIZE];

    if (stock != NULL) {
        stock_logfont(stock, logfont);
        gui_gdi_request_of(logfont, request_out);
        if (stock->drawn_face != NULL) {
            uint32_t at = 0;

            for (; stock->drawn_face[at] != '\0' && at + 1 < GUI_FONT_FACE_SIZE; at++) {
                request_out->face[at] = stock->drawn_face[at];
            }
            request_out->face[at] = '\0';
            request_out->height = stock->drawn_height;
        }
        return true;
    }

    const GuiGdiObject *object = created_of(objects, handle);

    if (object == NULL || object->kind != GuiGdiFont) {
        return false;
    }
    gui_gdi_request_of(object->logfont, request_out);

    return true;
}

const GfxColor *gui_gdi_default_palette(void)
{
    return default_palette;
}

bool gui_gdi_slot(const GuiGdiObjects *objects, uint32_t handle, uint32_t *slot_out)
{
    ObjectPoolRef ref;

    if (created_of(objects, handle) == NULL || !live_ref(objects, handle, &ref)) {
        return false;
    }

    *slot_out = ref.index;

    return true;
}

uint32_t gui_gdi_object_type(const GuiGdiObjects *objects, uint32_t handle)
{
    GuiGdiObject object;

    if (!gui_gdi_find(objects, handle, &object)) {
        return 0;
    }

    switch (object.kind) {
    case GuiGdiPen:
        return GUI_OBJ_PEN;
    case GuiGdiBrush:
        return GUI_OBJ_BRUSH;
    case GuiGdiFont:
        return GUI_OBJ_FONT;
    case GuiGdiBitmap:
        return GUI_OBJ_BITMAP;
    case GuiGdiPalette:
        return GUI_OBJ_PAL;
    case GuiGdiRegion:
        return GUI_OBJ_REGION;
    case GuiGdiMetafileDc:
        return GUI_OBJ_METADC;
    case GuiGdiMetafile:
        return GUI_OBJ_METAFILE;
    default:
        return 0;
    }
}

static void free_created(GuiGdiObjects *objects, uint32_t handle, GuiGdiFreed freed, void *context)
{
    ObjectPoolRef ref;
    GuiGdiObject *object = created_of(objects, handle);

    if (object == NULL || !live_ref(objects, handle, &ref)) {
        return;
    }

    uint32_t copy = object->kind == GuiGdiBrush ? object->pattern_bitmap : 0;

    if (freed != NULL) {
        freed(context, object, ref.index);
    }
    object_pool_free(&objects->pool, ref);
    if (copy != 0) {
        free_created(objects, copy, freed, context);
    }
}

bool gui_gdi_delete(GuiGdiObjects *objects, uint32_t handle, bool selected, GuiGdiFreed freed,
                    void *context)
{
    GuiGdiObject fixed;

    if (fixed_of(handle, &fixed)) {
        return true;
    }

    if (created_of(objects, handle) == NULL) {
        return false;
    }

    if (!selected) {
        free_created(objects, handle, freed, context);
    }

    return true;
}

typedef struct Release
{
    GuiGdiObjects *objects;
    GuiGdiFreed freed;
    void *context;
} Release;

static void release_one(void *object, void *context)
{
    const Release *release = context;
    const GuiGdiObject *gdi = object;
    ObjectPoolRef ref;

    if (release->freed != NULL && ref_of(gdi->handle, &ref)) {
        release->freed(release->context, gdi, ref.index);
    }
}

uint32_t gui_gdi_release_owner(GuiGdiObjects *objects, uint32_t owner_pid, GuiGdiFreed freed,
                               void *context)
{
    Release release = {objects, freed, context};

    return object_pool_release_owner(&objects->pool, owner_pid, release_one, &release);
}

GuiGdiObject *gui_gdi_next_owned(GuiGdiObjects *objects, uint32_t *cursor, gui_gdi_kind_t kind,
                                 uint32_t owner_pid)
{
    while (*cursor < GUI_GDI_CAPACITY) {
        uint32_t index = (*cursor)++;

        if (objects->slots[index].used && objects->slots[index].owner == owner_pid &&
            objects->storage[index].kind == kind) {
            return &objects->storage[index];
        }
    }

    return NULL;
}

uint32_t gui_gdi_live(const GuiGdiObjects *objects)
{
    return object_pool_live(&objects->pool);
}

static void put_u32(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1] = (uint8_t) (value >> 8);
    out[offset + 2] = (uint8_t) (value >> 16);
    out[offset + 3] = (uint8_t) (value >> 24);
}

bool gui_gdi_names_entry(uint32_t color)
{
    return (color & 0xFF000000U) == GUI_GDI_PALETTE_ENTRY;
}

/* An entry's number is the same both ways. */
uint32_t gui_gdi_given_color(GfxColor color)
{
    if (gui_gdi_names_entry(color)) {
        return color;
    }

    return GFX_COLOR_RED(color) | (GFX_COLOR_GREEN(color) << 8) | (GFX_COLOR_BLUE(color) << 16);
}

static void put_u16(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1] = (uint8_t) (value >> 8);
}

/* BITMAP, and for a DIB section the BITMAPINFOHEADER and bit fields after it. */
static uint32_t describe_bitmap(const GuiGdiBitmapInfo *bitmap, uint8_t *out)
{
    uint32_t stride = bitmap->section ? ((bitmap->width * bitmap->bits + 31U) / 32U) * 4U
                                      : ((bitmap->width * bitmap->bits + 15U) / 16U) * 2U;

    put_u32(out, 0, bitmap->section ? 0 : bitmap->type);
    put_u32(out, 4, bitmap->width);
    put_u32(out, 8, bitmap->height);
    put_u32(out, 12, stride);
    put_u16(out, 16, bitmap->planes);
    put_u16(out, 18, bitmap->bits);
    put_u32(out, 20, bitmap->section ? bitmap->section_bits : 0);
    if (!bitmap->section) {
        return GUI_DIBSECTION_SIZE;
    }

    put_u32(out, 24, BITMAP_INFO_HEADER_SIZE);
    put_u32(out, 28, bitmap->width);
    put_u32(out, 32, (uint32_t) bitmap->section_height);
    put_u16(out, 36, 1);
    put_u16(out, 38, bitmap->bits);
    put_u32(out, 44, stride * bitmap->height);
    put_u32(out, 56, bitmap->section_colors);
    if (bitmap->section_fields != GfxFieldsNone) {
        static const uint32_t masks[3][3] = {
            {0x7C00U, 0x03E0U, 0x001FU},
            {0xF800U, 0x07E0U, 0x001FU},
            {0xFF0000U, 0x00FF00U, 0x0000FFU},
        };
        const uint32_t *mask = masks[bitmap->section_fields - GfxFields555];

        put_u32(out, 40, GUI_BI_BITFIELDS);
        put_u32(out, 64, mask[0]);
        put_u32(out, 68, mask[1]);
        put_u32(out, 72, mask[2]);
    }

    return GUI_DIBSECTION_SIZE;
}

/* A stock font's LOGFONTA, or a created one's as it was given. */
static uint32_t describe_font(const GuiGdiObject *object, uint8_t *out)
{
    const StockFont *stock = stock_font(object->handle);

    if (stock != NULL) {
        stock_logfont(stock, out);
    } else {
        for (uint32_t index = 0; index < GUI_LOGFONT_SIZE; index++) {
            out[index] = object->logfont[index];
        }
    }

    return GUI_LOGFONT_SIZE;
}

uint32_t gui_gdi_describe(const GuiGdiObjects *objects, uint32_t handle, uint8_t *out)
{
    GuiGdiObject object;

    for (uint32_t index = 0; index < GUI_GDI_DESCRIPTION_SIZE; index++) {
        out[index] = 0;
    }
    if (!gui_gdi_find(objects, handle, &object)) {
        return 0;
    }

    switch (object.kind) {
    case GuiGdiPen:
        put_u32(out, 0, object.visible ? PS_SOLID : PS_NULL);
        put_u32(out, 4, object.width);
        put_u32(out, 12, gui_gdi_given_color(object.color));
        return GUI_LOGPEN_SIZE;
    case GuiGdiBrush:
        put_u32(out, 0, !object.visible ? GUI_BS_NULL : object.style);
        put_u32(out, 4, gui_gdi_given_color(object.color));
        put_u32(out, 8,
                object.pattern                   ? GUI_HALFTONE_BITMAP
                : object.style == GUI_BS_PATTERN ? object.pattern_bitmap
                                                 : object.hatch);
        return GUI_LOGBRUSH_SIZE;
    case GuiGdiFont:
        return describe_font(&object, out);
    case GuiGdiBitmap:
        return describe_bitmap(&object.bitmap, out);
    case GuiGdiPalette:
        put_u16(out, 0, object.colors);
        return 4;
    default:
        return 0;
    }
}
