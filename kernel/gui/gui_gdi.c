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
    {GUI_STOCK_HANDLE(GUI_STOCK_WHITE_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0xFF, 0xFF, 0xFF)},
    {GUI_STOCK_HANDLE(GUI_STOCK_LTGRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0xC0, 0xC0, 0xC0)},
    {GUI_STOCK_HANDLE(GUI_STOCK_GRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x80, 0x80, 0x80)},
    /* Dithered on the reference machine's 256 colours; solid here. */
    {GUI_STOCK_HANDLE(GUI_STOCK_DKGRAY_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x40, 0x40, 0x40)},
    {GUI_STOCK_HANDLE(GUI_STOCK_BLACK_BRUSH), GuiGdiBrush, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {GUI_STOCK_HANDLE(GUI_STOCK_NULL_BRUSH), GuiGdiBrush, false, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {GUI_STOCK_HANDLE(GUI_STOCK_WHITE_PEN), GuiGdiPen, true, 1, GFX_RGB(0xFF, 0xFF, 0xFF)},
    {GUI_STOCK_HANDLE(GUI_STOCK_BLACK_PEN), GuiGdiPen, true, 1, GFX_RGB(0x00, 0x00, 0x00)},
    {GUI_STOCK_HANDLE(GUI_STOCK_NULL_PEN), GuiGdiPen, false, 1, GFX_RGB(0x00, 0x00, 0x00)},
    /* Then 9 to 17 (Q07HANDL): the fonts' handles are Windows 95's, from another range. */
    {GUI_STOCK_HANDLE(9U), GuiGdiOther, false, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x088U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x08CU, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x090U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x094U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x098U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {GUI_STOCK_HANDLE(10U), GuiGdiOther, false, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x09CU, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
    {0x110U, GuiGdiFont, true, 0, GFX_RGB(0x00, 0x00, 0x00)},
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
        GuiGdiObject brush = {handle, GuiGdiBrush, true, 0,
                              gui_system_color((handle - GUI_SYSTEM_BRUSH_BASE) / 4U)};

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
    GuiGdiObject model = {0, GuiGdiPen, visible, width == 0 ? 1 : width, color};

    return create(objects, owner_pid, &model);
}

uint32_t gui_gdi_create_brush(GuiGdiObjects *objects, uint32_t owner_pid, GfxColor color)
{
    /* Only black was measured to come back as a stock object (PROVISIONAL for the rest). */
    if (color == stock[GUI_STOCK_BLACK_BRUSH].color) {
        return stock[GUI_STOCK_BLACK_BRUSH].handle;
    }

    GuiGdiObject model = {0, GuiGdiBrush, true, 0, color};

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
