/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dc.h"

#include <stddef.h>

#include "gui_gdi.h"

#define HDC_BASE 0x0400U
#define HDC_TAG 1U
#define HDC_INDEX_SHIFT 2U
#define HDC_GENERATION_SHIFT 16U
#define HDC_LOW_MASK 0xFFFFU

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << HDC_GENERATION_SHIFT) |
           (HDC_BASE + (ref.index << HDC_INDEX_SHIFT) + HDC_TAG);
}

static bool ref_of(uint32_t hdc, ObjectPoolRef *ref)
{
    uint32_t low = hdc & HDC_LOW_MASK;

    if (low < HDC_BASE || (low & ((1U << HDC_INDEX_SHIFT) - 1)) != HDC_TAG) {
        return false;
    }

    ref->index = (low - HDC_BASE) >> HDC_INDEX_SHIFT;
    ref->generation = hdc >> HDC_GENERATION_SHIFT;

    return ref->index < GUI_DC_CAPACITY;
}

void gui_dcs_init(GuiDcs *dcs)
{
    object_pool_init(&dcs->pool, dcs->slots, dcs->storage, sizeof(GuiDc), GUI_DC_CAPACITY);
}

GuiDc *gui_dc_create(GuiDcs *dcs, uint32_t owner_pid, uint32_t owner_tid, uint32_t hwnd,
                     int32_t origin_x, int32_t origin_y, RECT clip)
{
    ObjectPoolRef ref;
    GuiDc *dc = object_pool_alloc(&dcs->pool, GUI_OBJECT_DC, owner_pid, &ref);

    if (dc == NULL) {
        return NULL;
    }

    dc->hdc = handle_of(ref);
    dc->owner_pid = owner_pid;
    dc->owner_tid = owner_tid;
    dc->hwnd = hwnd;
    dc->origin_x = origin_x;
    dc->origin_y = origin_y;
    dc->clip = clip;
    dc->text_color = GFX_RGB(0x00, 0x00, 0x00);
    dc->background_color = GFX_RGB(0xFF, 0xFF, 0xFF);
    dc->background_mode = GUI_BK_OPAQUE;
    dc->pen = gui_gdi_stock(GUI_STOCK_BLACK_PEN);
    dc->brush = gui_gdi_stock(GUI_STOCK_WHITE_BRUSH);
    dc->font = gui_gdi_stock(GUI_STOCK_SYSTEM_FONT);
    dc->position_x = 0;
    dc->position_y = 0;
    dc->bitmap = 0;
    dc->palette = gui_gdi_stock(GUI_STOCK_DEFAULT_PALETTE);
    dc->stretch_mode = 1U;
    dc->text_align = 0;

    return dc;
}

GuiDc *gui_dc_create_memory(GuiDcs *dcs, uint32_t owner_pid, uint32_t owner_tid)
{
    RECT clip = {0, 0, 1, 1};
    GuiDc *dc = gui_dc_create(dcs, owner_pid, owner_tid, 0, 0, 0, clip);

    if (dc != NULL) {
        dc->memory = true;
        dc->bitmap = GUI_DEFAULT_BITMAP;
    }

    return dc;
}

GuiDc *gui_dc_find(GuiDcs *dcs, uint32_t hdc)
{
    ObjectPoolRef ref;

    if (!ref_of(hdc, &ref)) {
        return NULL;
    }

    return object_pool_find(&dcs->pool, ref, GUI_OBJECT_DC, OBJECT_POOL_ANY);
}

bool gui_dc_free(GuiDcs *dcs, uint32_t hdc)
{
    ObjectPoolRef ref;

    return gui_dc_find(dcs, hdc) != NULL && ref_of(hdc, &ref) && object_pool_free(&dcs->pool, ref);
}

uint32_t gui_dc_release_owner(GuiDcs *dcs, uint32_t owner_pid)
{
    return object_pool_release_owner(&dcs->pool, owner_pid, NULL, NULL);
}

bool gui_dc_selects(const GuiDcs *dcs, uint32_t object)
{
    for (uint32_t index = 0; index < GUI_DC_CAPACITY; index++) {
        const GuiDc *dc = &dcs->storage[index];

        if (dcs->slots[index].used &&
            (dc->pen == object || dc->brush == object || dc->font == object ||
             (dc->memory && dc->bitmap == object))) {
            return true;
        }
    }

    return false;
}

GuiDc *gui_dc_selecting_bitmap(GuiDcs *dcs, uint32_t bitmap)
{
    for (uint32_t index = 0; index < GUI_DC_CAPACITY; index++) {
        GuiDc *dc = &dcs->storage[index];

        if (dcs->slots[index].used && dc->memory && dc->bitmap == bitmap) {
            return dc;
        }
    }

    return NULL;
}

uint32_t gui_dc_live(const GuiDcs *dcs)
{
    return object_pool_live(&dcs->pool);
}
