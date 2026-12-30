/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_dc.h"

#include <stddef.h>

#include "gui_gdi.h"
#include "gui_region.h"
#include "libk.h"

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

    return ref->index < GUI_DC_MOST;
}

void gui_dcs_init(GuiDcs *dcs)
{
    object_pool_init(&dcs->pool, dcs->slots, dcs->storage, sizeof(GuiDc), GUI_DC_FIRST);
    dcs->dropped = NULL;
    dcs->dropped_context = NULL;
    dcs->place = NULL;
    dcs->place_context = NULL;
}

void gui_dcs_grow_by(GuiDcs *dcs, object_pool_room_fn room, void *room_context)
{
    memset(dcs->parts, 0, sizeof(dcs->parts));
    object_pool_grow_by(&dcs->pool, dcs->parts, GUI_DC_PART, GUI_DC_MOST, room, room_context);
}

void gui_dcs_set_dropped(GuiDcs *dcs, GuiDcDropped dropped, void *context)
{
    dcs->dropped = dropped;
    dcs->dropped_context = context;
}

void gui_dcs_set_place(GuiDcs *dcs, GuiDcPlace place, void *context)
{
    dcs->place = place;
    dcs->place_context = context;
}

static void drop(GuiDcs *dcs, const GuiDc *state)
{
    if (dcs->dropped != NULL) {
        dcs->dropped(dcs->dropped_context, state);
    }
}

GuiDc *gui_dc_create(GuiDcs *dcs, uint32_t owner_pid, uint32_t hwnd, int32_t origin_x,
                     int32_t origin_y, RECT clip)
{
    ObjectPoolRef ref;
    GuiDc *dc = object_pool_alloc(&dcs->pool, GUI_OBJECT_DC, owner_pid, &ref);

    if (dc == NULL) {
        return NULL;
    }

    dc->hdc = handle_of(ref);
    dc->owner_pid = owner_pid;
    dc->hwnd = hwnd;
    dc->covers = GuiDcStays;
    dc->kept = false;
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
    gui_mapping_init(&dc->mapping);
    dc->rop2 = GUI_R2_COPYPEN;
    dc->poly_fill_mode = GUI_ALTERNATE;
    dc->arc_direction = GUI_AD_COUNTERCLOCKWISE;
    dc->saved_levels = 0;
    dc->saved = 0;
    dc->clip_region = 0;
    dc->meta_region = 0;
    dc->visible_flags = 0;
    dc->visible_hwnd = 0;
    dc->icm_mode = GUI_ICM_OFF;

    return dc;
}

GuiDc *gui_dc_create_memory(GuiDcs *dcs, uint32_t owner_pid)
{
    RECT clip = {0, 0, 1, 1};
    GuiDc *dc = gui_dc_create(dcs, owner_pid, 0, 0, 0, clip);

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

    GuiDc *dc = object_pool_find(&dcs->pool, ref, GUI_OBJECT_DC, OBJECT_POOL_ANY);

    if (dc != NULL && dc->covers != GuiDcStays && dcs->place != NULL) {
        dcs->place(dcs->place_context, dc);
    }

    return dc;
}

/* The state a name of SaveDC's own gives, one the table made and still holds. */
static GuiDc *state_named(const GuiDcs *dcs, uint32_t name)
{
    ObjectPoolRef ref;

    return ref_of(name, &ref)
               ? object_pool_find(&dcs->pool, ref, GUI_OBJECT_DC_STATE, OBJECT_POOL_ANY)
               : NULL;
}

static void free_named(GuiDcs *dcs, uint32_t name)
{
    ObjectPoolRef ref;

    if (ref_of(name, &ref)) {
        (void) object_pool_free(&dcs->pool, ref);
    }
}

/* The newest state of a DC that has one goes. */
static void forget_newest(GuiDcs *dcs, GuiDc *dc)
{
    uint32_t name = dc->saved;
    const GuiDc *state = state_named(dcs, name);

    dc->saved = state->saved;
    dc->saved_levels = state->saved_levels;
    drop(dcs, state);
    free_named(dcs, name);
}

bool gui_dc_free(GuiDcs *dcs, uint32_t hdc)
{
    GuiDc *dc = gui_dc_find(dcs, hdc);

    if (dc == NULL) {
        return false;
    }

    while (dc->saved_levels != 0) {
        forget_newest(dcs, dc);
    }
    drop(dcs, dc);
    free_named(dcs, hdc);

    return true;
}

/* A DC or a state kept for one: a state has its DC's owner, so both are met here. */
static void release_one(void *object, void *context)
{
    drop(context, object);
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
    uint32_t cursor = 0;
    const GuiDc *state;

    while ((state = object_pool_next(&dcs->pool, OBJECT_POOL_ANY, &cursor)) != NULL) {
        if (holds(state, object)) {
            return true;
        }
    }

    return false;
}

GuiDc *gui_dc_selecting_bitmap(GuiDcs *dcs, uint32_t bitmap)
{
    uint32_t cursor = 0;
    GuiDc *dc;

    while ((dc = object_pool_next(&dcs->pool, GUI_OBJECT_DC, &cursor)) != NULL) {
        if (dc->memory && dc->bitmap == bitmap) {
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
    ObjectPoolRef ref;
    GuiDc *state = object_pool_alloc(&dcs->pool, GUI_OBJECT_DC_STATE, dc->owner_pid, &ref);

    if (state == NULL) {
        return 0;
    }

    *state = *dc;
    state->meta_region = 0;
    /* A path is the DC's alone: SaveDC keeps none and RestoreDC leaves it (PROVISIONAL). */
    state->path = 0;
    dc->saved = handle_of(ref);
    dc->saved_levels++;

    return dc->saved_levels;
}

bool gui_dc_restore(GuiDcs *dcs, GuiDc *dc, int32_t level)
{
    int32_t held = (int32_t) dc->saved_levels;
    int32_t target = level > 0 ? level : held + (level == 0 ? -1 : level) + 1;

    if (target < 1 || target > held) {
        return false;
    }

    while (dc->saved_levels > (uint32_t) target) {
        forget_newest(dcs, dc);
    }

    uint32_t name = dc->saved;
    GuiDc live = *dc;
    uint32_t live_meta = dc->meta_region;

    uint32_t live_path = dc->path;

    live.meta_region = 0;
    live.path = 0;
    drop(dcs, &live);

    /* Its levels too: what the state held when it was kept. */
    *dc = *state_named(dcs, name);
    dc->hdc = live.hdc;
    dc->owner_pid = live.owner_pid;
    dc->hwnd = live.hwnd;
    dc->covers = live.covers;
    dc->origin_x = live.origin_x;
    dc->origin_y = live.origin_y;
    dc->caret_hidden = live.caret_hidden;
    dc->memory = live.memory;
    dc->meta_region = live_meta;
    dc->path = live_path;
    dc->visible_flags = live.visible_flags;
    dc->visible_hwnd = live.visible_hwnd;
    if (!live.memory) {
        dc->clip = live.clip;
    }
    free_named(dcs, name);

    return true;
}

GuiDc *gui_dc_saved_state(GuiDcs *dcs, uint32_t hdc, uint32_t level)
{
    GuiDc *state = gui_dc_find(dcs, hdc);

    if (state == NULL || level == 0 || level > state->saved_levels) {
        return NULL;
    }
    /* A state's own count of levels is the one below it. */
    while (state->saved_levels >= level) {
        state = state_named(dcs, state->saved);
    }

    return state;
}

int32_t gui_dc_device_x(const GuiDc *dc, int32_t x)
{
    return gui_axis_to_device(&dc->mapping.x, x);
}

int32_t gui_dc_device_y(const GuiDc *dc, int32_t y)
{
    return gui_axis_to_device(&dc->mapping.y, y);
}

bool gui_dc_scales(const GuiDc *dc)
{
    return !gui_axis_moves(&dc->mapping.x) || !gui_axis_moves(&dc->mapping.y);
}

int32_t gui_dc_device_width(const GuiDc *dc, int32_t x, int32_t width)
{
    return gui_axis_device_extent(&dc->mapping.x, x, width);
}

int32_t gui_dc_device_height(const GuiDc *dc, int32_t y, int32_t height)
{
    return gui_axis_device_extent(&dc->mapping.y, y, height);
}

int32_t gui_dc_logical_x(const GuiDc *dc, int32_t x)
{
    return gui_axis_to_logical(&dc->mapping.x, x);
}

int32_t gui_dc_logical_y(const GuiDc *dc, int32_t y)
{
    return gui_axis_to_logical(&dc->mapping.y, y);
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

RECT gui_dc_screen_area(const GuiDc *dc, RECT rect)
{
    return gui_rect_around(gui_dc_screen_rect(dc, rect), 0);
}

RECT gui_dc_logical_rect(const GuiDc *dc, RECT rect)
{
    RECT logical = {gui_dc_logical_x(dc, rect.left - dc->origin_x),
                    gui_dc_logical_y(dc, rect.top - dc->origin_y),
                    gui_dc_logical_x(dc, rect.right - dc->origin_x),
                    gui_dc_logical_y(dc, rect.bottom - dc->origin_y)};

    return logical;
}
