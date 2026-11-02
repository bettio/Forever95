/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_defer.h"

#include <stddef.h>

/* Clear of every other handle the window system gives out (windows, DCs, GDI objects, menus). */
#define HDWP_BASE 0x1800U
#define HDWP_TAG 1U
#define HDWP_INDEX_SHIFT 2U
#define HDWP_GENERATION_SHIFT 16U
#define HDWP_LOW_MASK 0xFFFFU

static uint32_t handle_of(ObjectPoolRef ref)
{
    return (ref.generation << HDWP_GENERATION_SHIFT) |
           (HDWP_BASE + (ref.index << HDWP_INDEX_SHIFT) + HDWP_TAG);
}

static bool ref_of(uint32_t handle, ObjectPoolRef *ref)
{
    uint32_t low = handle & HDWP_LOW_MASK;

    if (low < HDWP_BASE || (low & ((1U << HDWP_INDEX_SHIFT) - 1)) != HDWP_TAG) {
        return false;
    }

    ref->index = (low - HDWP_BASE) >> HDWP_INDEX_SHIFT;
    ref->generation = handle >> HDWP_GENERATION_SHIFT;

    return ref->index < GUI_DEFER_CAPACITY;
}

void gui_defers_init(GuiDefers *defers)
{
    object_pool_init(&defers->pool, defers->slots, defers->storage, sizeof(GuiDefer),
                     GUI_DEFER_CAPACITY);
}

GuiDefer *gui_defer_begin(GuiDefers *defers, uint32_t owner_pid, uint32_t owner_tid)
{
    ObjectPoolRef ref;
    GuiDefer *defer = object_pool_alloc(&defers->pool, GUI_OBJECT_DEFER, owner_pid, &ref);

    if (defer == NULL) {
        return NULL;
    }

    defer->handle = handle_of(ref);
    defer->owner_pid = owner_pid;
    defer->owner_tid = owner_tid;

    return defer;
}

GuiDefer *gui_defer_find(GuiDefers *defers, uint32_t handle)
{
    ObjectPoolRef ref;

    if (!ref_of(handle, &ref)) {
        return NULL;
    }

    return object_pool_find(&defers->pool, ref, GUI_OBJECT_DEFER, OBJECT_POOL_ANY);
}

bool gui_defer_add(GuiDefer *defer, const GuiDeferEntry *entry)
{
    if (defer->ending || defer->count == GUI_DEFER_ENTRIES) {
        return false;
    }

    defer->entries[defer->count++] = *entry;

    return true;
}

uint32_t gui_defer_index(const GuiDefers *defers, const GuiDefer *defer)
{
    return (uint32_t) (defer - defers->storage);
}

void gui_defer_free(GuiDefers *defers, GuiDefer *defer)
{
    ObjectPoolRef ref;

    if (defer != NULL && ref_of(defer->handle, &ref)) {
        (void) object_pool_free(&defers->pool, ref);
    }
}

uint32_t gui_defers_release(GuiDefers *defers, uint32_t owner_pid)
{
    return object_pool_release_owner(&defers->pool, owner_pid, NULL, NULL);
}

uint32_t gui_defers_live(const GuiDefers *defers)
{
    return object_pool_live(&defers->pool);
}
