/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_window.h"

#include <stddef.h>

#include "libk.h"

#define HWND_BASE 0x0280U
#define HWND_TAG 2U
#define HWND_INDEX_SHIFT 2U
#define HWND_GENERATION_SHIFT 16U
#define HWND_LOW_MASK 0xFFFFU

_Static_assert(HWND_BASE + 4U * GUI_WINDOW_CAPACITY + HWND_TAG <= HWND_LOW_MASK,
               "every slot fits the low half of an HWND");
_Static_assert(HWND_BASE % 4U == 0, "the base keeps the tag in the low two bits");
_Static_assert(OBJECT_POOL_GENERATION_MAX <= 0xFFFFU, "a generation fits the high half");

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << HWND_GENERATION_SHIFT) |
           (HWND_BASE + (ref.index << HWND_INDEX_SHIFT) + HWND_TAG);
}

static bool ref_of(uint32_t hwnd, ObjectPoolRef *ref)
{
    uint32_t low = hwnd & HWND_LOW_MASK;

    if (low < HWND_BASE || (low & ((1U << HWND_INDEX_SHIFT) - 1)) != HWND_TAG) {
        return false;
    }

    ref->index = (low - HWND_BASE) >> HWND_INDEX_SHIFT;
    ref->generation = hwnd >> HWND_GENERATION_SHIFT;

    return ref->index < GUI_WINDOW_CAPACITY;
}

void gui_windows_init(GuiWindows *windows)
{
    object_pool_init(&windows->pool, windows->slots, windows->storage, sizeof(GuiWindow),
                     GUI_WINDOW_CAPACITY);
    windows->order_len = 0;
    windows->default_placed = 0;
}

static uint32_t slot_of(const GuiWindows *windows, const GuiWindow *window)
{
    return (uint32_t) (window - windows->storage);
}

static void unlink(GuiWindows *windows, uint32_t slot)
{
    uint32_t kept = 0;

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        if (windows->order[depth] != slot) {
            windows->order[kept++] = windows->order[depth];
        }
    }

    windows->order_len = kept;
}

static void link_on_top(GuiWindows *windows, uint32_t slot)
{
    memmove(&windows->order[1], &windows->order[0], windows->order_len);
    windows->order[0] = (uint8_t) slot;
    windows->order_len++;
}

GuiWindow *gui_window_create(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid)
{
    ObjectPoolRef ref;
    GuiWindow *window = object_pool_alloc(&windows->pool, GUI_OBJECT_WINDOW, owner_pid, &ref);

    if (window == NULL) {
        return NULL;
    }

    window->hwnd = handle_of(ref);
    window->owner_pid = owner_pid;
    window->owner_tid = owner_tid;
    link_on_top(windows, ref.index);

    return window;
}

GuiWindow *gui_window_find(GuiWindows *windows, uint32_t hwnd)
{
    ObjectPoolRef ref;

    if (!ref_of(hwnd, &ref)) {
        return NULL;
    }

    return object_pool_find(&windows->pool, ref, GUI_OBJECT_WINDOW, OBJECT_POOL_ANY);
}

bool gui_window_free(GuiWindows *windows, uint32_t hwnd)
{
    ObjectPoolRef ref;

    if (gui_window_find(windows, hwnd) == NULL || !ref_of(hwnd, &ref)) {
        return false;
    }

    unlink(windows, ref.index);

    return object_pool_free(&windows->pool, ref);
}

static void unlink_released(void *object, void *context)
{
    GuiWindows *windows = context;

    unlink(windows, slot_of(windows, object));
}

uint32_t gui_window_release_owner(GuiWindows *windows, uint32_t owner_pid)
{
    return object_pool_release_owner(&windows->pool, owner_pid, unlink_released, windows);
}

GuiWindow *gui_window_next(GuiWindows *windows, uint32_t *cursor)
{
    while (*cursor < GUI_WINDOW_CAPACITY) {
        uint32_t index = (*cursor)++;

        if (windows->slots[index].used) {
            return &windows->storage[index];
        }
    }

    return NULL;
}

uint32_t gui_window_live(const GuiWindows *windows)
{
    return object_pool_live(&windows->pool);
}

uint32_t gui_window_default_place(GuiWindows *windows)
{
    if (gui_window_live(windows) <= 1) {
        windows->default_placed = 0;
    }

    return windows->default_placed++;
}

void gui_window_raise(GuiWindows *windows, const GuiWindow *window)
{
    uint32_t slot = slot_of(windows, window);

    unlink(windows, slot);
    link_on_top(windows, slot);
}

GuiWindow *gui_window_at_depth(GuiWindows *windows, uint32_t depth)
{
    return depth < windows->order_len ? &windows->storage[windows->order[depth]] : NULL;
}

uint32_t gui_window_depth(const GuiWindows *windows, const GuiWindow *window)
{
    uint32_t slot = slot_of(windows, window);
    uint32_t depth = 0;

    while (depth < windows->order_len && windows->order[depth] != slot) {
        depth++;
    }

    return depth;
}

void gui_window_visible_region(GuiWindows *windows, const GuiWindow *window, RECT screen,
                               GuiRegion *region_out)
{
    RECT nothing = {0, 0, 0, 0};

    gui_region_init(region_out,
                    window->visible ? gui_rect_intersect(window->window, screen) : nothing);

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *above = &windows->storage[windows->order[depth]];

        if (above == window) {
            break;
        }
        if (above->visible) {
            gui_region_subtract(region_out, above->window);
        }
    }
}

void gui_window_desktop_region(GuiWindows *windows, RECT area, RECT screen, GuiRegion *region_out)
{
    gui_region_init(region_out, gui_rect_intersect(area, screen));

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *window = &windows->storage[windows->order[depth]];

        if (window->visible) {
            gui_region_subtract(region_out, window->window);
        }
    }
}
