/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_gdi.h"

#include <stddef.h>

#include "gui_paint.h"

#define GDI_BASE 0x0600U
#define GDI_TAG 3U
#define GDI_INDEX_SHIFT 2U
#define GDI_GENERATION_SHIFT 16U
#define GDI_LOW_MASK 0xFFFFU

/* Q06METR and Q14GDI: the stock brushes' and pens' colours. */
static const GuiGdiObject stock[GUI_STOCK_COUNT] = {
    {GUI_STOCK_HANDLE(GUI_STOCK_WHITE_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0xFF, 0xFF, 0xFF),
     false},
    {GUI_STOCK_HANDLE(GUI_STOCK_LTGRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0xC0, 0xC0, 0xC0),
     false},
    {GUI_STOCK_HANDLE(GUI_STOCK_GRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x80, 0x80, 0x80),
     false},
    /* Dithered on the reference machine's 256 colours; solid here. */
    {GUI_STOCK_HANDLE(GUI_STOCK_DKGRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x40, 0x40, 0x40),
     false},
    {GUI_STOCK_HANDLE(GUI_STOCK_BLACK_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x00, 0x00, 0x00),
     false},
    {GUI_STOCK_HANDLE(GUI_STOCK_NULL_BRUSH), GuiGdiBrush, false, 0, GFX_RGB(0x00, 0x00, 0x00),
     false},
    {GUI_STOCK_HANDLE(GUI_STOCK_WHITE_PEN), GuiGdiPen, true, 1, GFX_RGB(0xFF, 0xFF, 0xFF), false},
    {GUI_STOCK_HANDLE(GUI_STOCK_BLACK_PEN), GuiGdiPen, true, 1, GFX_RGB(0x00, 0x00, 0x00), false},
    {GUI_STOCK_HANDLE(GUI_STOCK_NULL_PEN), GuiGdiPen, false, 1, GFX_RGB(0x00, 0x00, 0x00), false},
    /* Then 9 to 17 (Q07HANDL): the fonts' handles are Windows 95's, from another range. */
    {GUI_STOCK_HANDLE(9U), GuiGdiOther, false, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x088U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x08CU, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x090U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x094U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x098U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {GUI_STOCK_HANDLE(10U), GuiGdiOther, false, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x09CU, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
    {0x110U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00), false},
};

/*
 * What GetObjectA says of the stock fonts: Windows 95's faces and heights,
 * of which only DEFAULT_GUI_FONT's was measured, as a dialog's font
 * (Q24FIND: MS Sans Serif, -11, weight 400; Q31DLGX: no pitch or family);
 * the others are PROVISIONAL. Text is drawn in the one font there is
 * whichever is selected.
 */
typedef struct StockFont
{
    uint32_t index;
    int32_t height;
    int32_t weight;
    uint8_t charset;
    uint8_t pitch_and_family;
    const char *face;
} StockFont;

#define FW_NORMAL 400
#define FW_BOLD 700
#define ANSI_CHARSET 0U
#define OEM_CHARSET 255U
#define FIXED_MODERN 0x31U
#define VARIABLE_SWISS 0x22U

static const StockFont stock_fonts[] = {
    {GUI_STOCK_OEM_FIXED_FONT, 12, FW_NORMAL, OEM_CHARSET, FIXED_MODERN, "Terminal"},
    {GUI_STOCK_ANSI_FIXED_FONT, 13, FW_NORMAL, ANSI_CHARSET, FIXED_MODERN, "Courier"},
    {GUI_STOCK_ANSI_VAR_FONT, 13, FW_NORMAL, ANSI_CHARSET, VARIABLE_SWISS, "MS Sans Serif"},
    {GUI_STOCK_SYSTEM_FONT, 16, FW_BOLD, ANSI_CHARSET, VARIABLE_SWISS, "System"},
    {GUI_STOCK_DEVICE_DEFAULT_FONT, 16, FW_BOLD, ANSI_CHARSET, VARIABLE_SWISS, "System"},
    {GUI_STOCK_SYSTEM_FIXED_FONT, 15, FW_NORMAL, ANSI_CHARSET, FIXED_MODERN, "Fixedsys"},
    {GUI_STOCK_DEFAULT_GUI_FONT, -11, FW_NORMAL, ANSI_CHARSET, 0, "MS Sans Serif"},
};

#define PS_SOLID 0U
#define PS_NULL 5U
#define BS_SOLID 0U
#define BS_NULL 1U
#define BS_PATTERN 3U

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
        GuiGdiObject brush = {
            handle, GuiGdiBrush, true, 0, gui_system_color((handle - GUI_SYSTEM_BRUSH_BASE) / 4U),
            false};

        *object_out = brush;
        return true;
    }
    if (handle == GUI_HALFTONE_BRUSH) {
        GuiGdiObject brush = {handle, GuiGdiBrush, true, 0, 0, true};

        *object_out = brush;
        return true;
    }

    return false;
}

static GuiGdiObject *created_of(const GuiGdiObjects *objects, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!ref_of(handle, &ref)) {
        return NULL;
    }

    GuiGdiObject *object = object_pool_find(&objects->pool, ref, GUI_OBJECT_PEN, OBJECT_POOL_ANY);

    return object != NULL
               ? object
               : object_pool_find(&objects->pool, ref, GUI_OBJECT_BRUSH, OBJECT_POOL_ANY);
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

static uint32_t create(GuiGdiObjects *objects, uint32_t owner_pid, const GuiGdiObject *model)
{
    ObjectPoolRef ref;
    uint32_t type = model->kind == GuiGdiPen ? GUI_OBJECT_PEN : GUI_OBJECT_BRUSH;
    GuiGdiObject *object = object_pool_alloc(&objects->pool, type, owner_pid, &ref);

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
    GuiGdiObject model = {0, GuiGdiPen, visible, width == 0 ? 1 : width, color, false};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_brush(GuiGdiObjects *objects, uint32_t owner_pid, GfxColor color)
{
    /* Only black was measured to come back as a stock object (PROVISIONAL for the rest). */
    if (color == stock[GUI_STOCK_BLACK_BRUSH].color) {
        return stock[GUI_STOCK_BLACK_BRUSH].handle;
    }

    GuiGdiObject model = {0, GuiGdiBrush, true, 0, color, false};

    return create(objects, owner_pid, &model);
}

static void free_created(GuiGdiObjects *objects, uint32_t handle)
{
    ObjectPoolRef ref;

    if (ref_of(handle, &ref)) {
        object_pool_free(&objects->pool, ref);
    }
}

bool gui_gdi_delete(GuiGdiObjects *objects, uint32_t handle, bool selected)
{
    GuiGdiObject fixed;

    if (fixed_of(handle, &fixed)) {
        return true;
    }

    if (created_of(objects, handle) == NULL) {
        return false;
    }

    if (!selected) {
        free_created(objects, handle);
    }

    return true;
}

uint32_t gui_gdi_release_owner(GuiGdiObjects *objects, uint32_t owner_pid)
{
    return object_pool_release_owner(&objects->pool, owner_pid, NULL, NULL);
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

static uint32_t colorref(GfxColor color)
{
    return GFX_COLOR_RED(color) | (GFX_COLOR_GREEN(color) << 8) | (GFX_COLOR_BLUE(color) << 16);
}

static uint32_t describe_font(uint32_t handle, uint8_t *out)
{
    for (uint32_t index = 0; index < sizeof(stock_fonts) / sizeof(stock_fonts[0]); index++) {
        const StockFont *font = &stock_fonts[index];

        if (gui_gdi_stock(font->index) != handle) {
            continue;
        }

        put_u32(out, 0, (uint32_t) font->height);
        put_u32(out, 16, (uint32_t) font->weight);
        out[23] = font->charset;
        out[27] = font->pitch_and_family;
        for (uint32_t at = 0; font->face[at] != '\0' && at + 1 < GUI_LOGFONT_FACE_SIZE; at++) {
            out[28 + at] = (uint8_t) font->face[at];
        }
        return GUI_LOGFONT_SIZE;
    }

    return 0;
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
        put_u32(out, 12, colorref(object.color));
        return GUI_LOGPEN_SIZE;
    case GuiGdiBrush:
        put_u32(out, 0, object.pattern ? BS_PATTERN : object.visible ? BS_SOLID : BS_NULL);
        put_u32(out, 4, colorref(object.color));
        put_u32(out, 8, object.pattern ? GUI_HALFTONE_BITMAP : 0);
        return GUI_LOGBRUSH_SIZE;
    case GuiGdiFont:
        return describe_font(handle, out);
    default:
        return 0;
    }
}
