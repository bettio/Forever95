/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_window.h"

#include <stddef.h>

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
    windows->next_sequence = 0;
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
    window->sequence = windows->next_sequence++;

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

    return gui_window_find(windows, hwnd) != NULL && ref_of(hwnd, &ref) &&
           object_pool_free(&windows->pool, ref);
}

uint32_t gui_window_release_owner(GuiWindows *windows, uint32_t owner_pid)
{
    return object_pool_release_owner(&windows->pool, owner_pid, NULL, NULL);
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
