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
    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        dcs->saved[index].hdc = 0;
    }
    dcs->dropped = NULL;
    dcs->dropped_context = NULL;
}

void gui_dcs_set_dropped(GuiDcs *dcs, GuiDcDropped dropped, void *context)
{
    dcs->dropped = dropped;
    dcs->dropped_context = context;
}

static void drop(GuiDcs *dcs, const GuiDc *state)
{
    if (dcs->dropped != NULL) {
        dcs->dropped(dcs->dropped_context, state);
    }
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
    dc->window_x = 0;
    dc->window_y = 0;
    dc->viewport_x = 0;
    dc->viewport_y = 0;
    dc->rop2 = GUI_R2_COPYPEN;
    dc->poly_fill_mode = GUI_ALTERNATE;
    dc->arc_direction = GUI_AD_COUNTERCLOCKWISE;
    dc->saved_levels = 0;
    dc->clip_region = 0;
    dc->meta_region = 0;
    dc->visible_flags = 0;
    dc->visible_hwnd = 0;
    dc->icm_mode = GUI_ICM_OFF;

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

static void forget_saved(GuiDcs *dcs, uint32_t hdc)
{
    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        if (dcs->saved[index].hdc == hdc) {
            drop(dcs, &dcs->saved[index].state);
            dcs->saved[index].hdc = 0;
        }
    }
}

bool gui_dc_free(GuiDcs *dcs, uint32_t hdc)
{
    ObjectPoolRef ref;
    GuiDc *dc = gui_dc_find(dcs, hdc);

    if (dc == NULL || !ref_of(hdc, &ref)) {
        return false;
    }

    forget_saved(dcs, hdc);
    drop(dcs, dc);

    return object_pool_free(&dcs->pool, ref);
}

static void release_one(void *object, void *context)
{
    GuiDcs *dcs = context;
    const GuiDc *dc = object;

    forget_saved(dcs, dc->hdc);
    drop(dcs, dc);
}

uint32_t gui_dc_release_owner(GuiDcs *dcs, uint32_t owner_pid)
{
    return object_pool_release_owner(&dcs->pool, owner_pid, release_one, dcs);
}

static bool holds(const GuiDc *dc, uint32_t object)
{
    return dc->pen == object || dc->brush == object || dc->font == object ||
           (dc->memory && dc->bitmap == object);
}

/*
 * A state SaveDC kept counts as selecting its objects, so a restore never
 * selects one that was deleted (PROVISIONAL: unmeasured).
 */
bool gui_dc_selects(const GuiDcs *dcs, uint32_t object)
{
    for (uint32_t index = 0; index < GUI_DC_CAPACITY; index++) {
        if (dcs->slots[index].used && holds(&dcs->storage[index], object)) {
            return true;
        }
    }
    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        if (dcs->saved[index].hdc != 0 && holds(&dcs->saved[index].state, object)) {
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

uint32_t gui_dc_save(GuiDcs *dcs, GuiDc *dc)
{
    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        GuiDcSaved *saved = &dcs->saved[index];

        if (saved->hdc == 0) {
            saved->hdc = dc->hdc;
            saved->level = dc->saved_levels + 1U;
            saved->state = *dc;
            saved->state.meta_region = 0;
            dc->saved_levels = saved->level;
            return saved->level;
        }
    }

    return 0;
}

bool gui_dc_restore(GuiDcs *dcs, GuiDc *dc, int32_t level)
{
    int32_t held = (int32_t) dc->saved_levels;
    int32_t target = level > 0 ? level : held + (level == 0 ? -1 : level) + 1;
    GuiDcSaved *kept = NULL;

    if (target < 1 || target > held) {
        return false;
    }

    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        GuiDcSaved *saved = &dcs->saved[index];

        if (saved->hdc != dc->hdc || saved->level < (uint32_t) target) {
            continue;
        }
        if (saved->level == (uint32_t) target) {
            kept = saved;
        } else {
            drop(dcs, &saved->state);
            saved->hdc = 0;
        }
    }
    if (kept == NULL) {
        return false;
    }

    GuiDc live = *dc;
    uint32_t live_meta = dc->meta_region;

    live.meta_region = 0;
    drop(dcs, &live);

    *dc = kept->state;
    dc->hdc = live.hdc;
    dc->owner_pid = live.owner_pid;
    dc->owner_tid = live.owner_tid;
    dc->hwnd = live.hwnd;
    dc->origin_x = live.origin_x;
    dc->origin_y = live.origin_y;
    dc->caret_hidden = live.caret_hidden;
    dc->memory = live.memory;
    dc->meta_region = live_meta;
    dc->visible_flags = live.visible_flags;
    dc->visible_hwnd = live.visible_hwnd;
    if (!live.memory) {
        dc->clip = live.clip;
    }
    dc->saved_levels = (uint32_t) target - 1U;
    kept->hdc = 0;

    return true;
}

GuiDc *gui_dc_saved_state(GuiDcs *dcs, uint32_t hdc, uint32_t level)
{
    for (uint32_t index = 0; index < GUI_DC_SAVED_CAPACITY; index++) {
        if (dcs->saved[index].hdc == hdc && dcs->saved[index].level == level) {
            return &dcs->saved[index].state;
        }
    }

    return NULL;
}

int32_t gui_dc_device_x(const GuiDc *dc, int32_t x)
{
    return x - dc->window_x + dc->viewport_x;
}

int32_t gui_dc_device_y(const GuiDc *dc, int32_t y)
{
    return y - dc->window_y + dc->viewport_y;
}

int32_t gui_dc_logical_x(const GuiDc *dc, int32_t x)
{
    return x - dc->viewport_x + dc->window_x;
}

int32_t gui_dc_logical_y(const GuiDc *dc, int32_t y)
{
    return y - dc->viewport_y + dc->window_y;
}

int32_t gui_dc_screen_x(const GuiDc *dc, int32_t x)
{
    return dc->origin_x + gui_dc_device_x(dc, x);
}

int32_t gui_dc_screen_y(const GuiDc *dc, int32_t y)
{
    return dc->origin_y + gui_dc_device_y(dc, y);
}

RECT gui_dc_screen_rect(const GuiDc *dc, RECT rect)
{
    RECT screen = {gui_dc_screen_x(dc, rect.left), gui_dc_screen_y(dc, rect.top),
                   gui_dc_screen_x(dc, rect.right), gui_dc_screen_y(dc, rect.bottom)};

    return screen;
}

RECT gui_dc_logical_rect(const GuiDc *dc, RECT rect)
{
    RECT logical = {gui_dc_logical_x(dc, rect.left - dc->origin_x),
                    gui_dc_logical_y(dc, rect.top - dc->origin_y),
                    gui_dc_logical_x(dc, rect.right - dc->origin_x),
                    gui_dc_logical_y(dc, rect.bottom - dc->origin_y)};

    return logical;
}
