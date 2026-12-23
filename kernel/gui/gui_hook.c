/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_hook.h"

#include <stddef.h>

#include "libk.h"

/* A hook's handle: its slot, and the slot's generation above it. */
#define HANDLE_BASE 0x0D00U
#define HANDLE_STEP 4U
#define GENERATION_SHIFT 16U

void gui_hooks_init(GuiHooks *hooks)
{
    memset(hooks, 0, sizeof(*hooks));
}

static uint32_t handle_of(const GuiHooks *hooks, uint32_t slot)
{
    return ((uint32_t) hooks->generations[slot] << GENERATION_SHIFT) |
           (HANDLE_BASE + HANDLE_STEP * slot);
}

static GuiHook *slot_of(GuiHooks *hooks, uint32_t handle)
{
    uint32_t low = handle & 0xFFFFU;

    if (low < HANDLE_BASE || (low - HANDLE_BASE) % HANDLE_STEP != 0) {
        return NULL;
    }

    uint32_t slot = (low - HANDLE_BASE) / HANDLE_STEP;

    if (slot >= GUI_HOOK_CAPACITY || !hooks->hooks[slot].used ||
        hooks->hooks[slot].handle != handle) {
        return NULL;
    }

    return &hooks->hooks[slot];
}

uint32_t gui_hooks_install(GuiHooks *hooks, int32_t type, uint32_t procedure, uint32_t pid,
                           uint32_t tid, uint32_t thread)
{
    for (uint32_t slot = 0; slot < GUI_HOOK_CAPACITY; slot++) {
        GuiHook *hook = &hooks->hooks[slot];

        if (hook->used) {
            continue;
        }

        hook->used = true;
        hook->handle = handle_of(hooks, slot);
        hook->type = type;
        hook->procedure = procedure;
        hook->owner_pid = pid;
        hook->owner_tid = tid;
        hook->thread = thread;
        hook->order = ++hooks->next_order;

        return hook->handle;
    }

    return 0;
}

static void free_slot(GuiHooks *hooks, GuiHook *hook)
{
    uint32_t slot = (uint32_t) (hook - hooks->hooks);

    memset(hook, 0, sizeof(*hook));
    hooks->generations[slot]++;
}

bool gui_hooks_remove(GuiHooks *hooks, uint32_t handle)
{
    GuiHook *hook = slot_of(hooks, handle);

    if (hook == NULL) {
        return false;
    }

    free_slot(hooks, hook);

    return true;
}

const GuiHook *gui_hooks_find(const GuiHooks *hooks, uint32_t handle)
{
    return slot_of((GuiHooks *) hooks, handle);
}

/*
 * A hook's place on the chain thread @p tid has: the thread's own hooks
 * first, then every thread's, the most recent first within each. 0 for a
 * hook not on that chain.
 */
static uint32_t rank(const GuiHook *hook, int32_t type, uint32_t tid)
{
    if (!hook->used || hook->type != type) {
        return 0;
    }
    if (hook->thread == tid && tid != 0) {
        return 0x80000000U | hook->order;
    }
    if (hook->thread == 0) {
        return hook->order;
    }

    return 0;
}

/* The hook of the highest rank below @p below on the chain, or NULL. */
static const GuiHook *highest_below(const GuiHooks *hooks, int32_t type, uint32_t tid,
                                    uint32_t below)
{
    const GuiHook *best = NULL;
    uint32_t best_rank = 0;

    for (uint32_t slot = 0; slot < GUI_HOOK_CAPACITY; slot++) {
        uint32_t place = rank(&hooks->hooks[slot], type, tid);

        if (place != 0 && place < below && place > best_rank) {
            best = &hooks->hooks[slot];
            best_rank = place;
        }
    }

    return best;
}

const GuiHook *gui_hooks_first(const GuiHooks *hooks, int32_t type, uint32_t tid)
{
    return highest_below(hooks, type, tid, 0xFFFFFFFFU);
}

const GuiHook *gui_hooks_after(const GuiHooks *hooks, uint32_t handle, uint32_t tid)
{
    const GuiHook *hook = gui_hooks_find(hooks, handle);
    uint32_t place = hook != NULL ? rank(hook, hook->type, tid) : 0;

    if (place == 0) {
        return NULL;
    }

    return highest_below(hooks, hook->type, tid, place);
}

void gui_hooks_release_owner(GuiHooks *hooks, uint32_t pid)
{
    for (uint32_t slot = 0; slot < GUI_HOOK_CAPACITY; slot++) {
        if (hooks->hooks[slot].used && hooks->hooks[slot].owner_pid == pid) {
            free_slot(hooks, &hooks->hooks[slot]);
        }
    }
}

void gui_hooks_release_thread(GuiHooks *hooks, uint32_t tid)
{
    for (uint32_t slot = 0; slot < GUI_HOOK_CAPACITY; slot++) {
        if (tid != 0 && hooks->hooks[slot].used && hooks->hooks[slot].thread == tid) {
            free_slot(hooks, &hooks->hooks[slot]);
        }
    }
}

uint32_t gui_hooks_live(const GuiHooks *hooks)
{
    uint32_t live = 0;

    for (uint32_t slot = 0; slot < GUI_HOOK_CAPACITY; slot++) {
        if (hooks->hooks[slot].used) {
            live++;
        }
    }

    return live;
}
