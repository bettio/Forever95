/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_next_active.h"

#include <stddef.h>

/* What a walk down the stacking order passes over beside what cannot be active. */
typedef struct Walk
{
    GuiWindows *windows;
    const GuiWindow *going;
    gui_usable_fn usable;
    bool takes_icons;
    bool takes_owners;
    bool takes_tools;
} Walk;

static bool takes(const Walk *walk, const GuiWindow *window)
{
    return window != walk->going && walk->usable(window) &&
           (walk->takes_icons || (window->style & WS_MINIMIZE) == 0) &&
           (walk->takes_tools || (window->ex_style & WS_EX_TOOLWINDOW) == 0) &&
           (walk->takes_owners || !gui_window_owns(walk->windows, window->hwnd, walk->going));
}

/* The first that a walk takes from one depth down to another, which it does not reach. */
static const GuiWindow *walk_down(const Walk *walk, uint32_t from, uint32_t to)
{
    for (uint32_t depth = from; depth < to; depth++) {
        const GuiWindow *window = gui_window_at_depth(walk->windows, depth);

        if (window != NULL && takes(walk, window)) {
            return window;
        }
    }

    return NULL;
}

/* The same all the way round: from a depth to the bottom, then from the top. */
static const GuiWindow *walk_round(const Walk *walk, uint32_t from)
{
    const GuiWindow *found = walk_down(walk, from, walk->windows->order_len);

    return found != NULL ? found : walk_down(walk, 0, from);
}

/* Where the windows begin that are not always on top. */
static uint32_t below_the_band(GuiWindows *windows)
{
    uint32_t depth = 0;

    while (depth < windows->order_len && gui_window_topmost(gui_window_at_depth(windows, depth))) {
        depth++;
    }

    return depth;
}

/* The depth under a window and under every window that owns it. */
static uint32_t below_its_owners(GuiWindows *windows, const GuiWindow *going)
{
    uint32_t below = 0;

    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window == going || gui_window_owns(windows, window->hwnd, going)) {
            below = depth + 1U;
        }
    }

    return below;
}

/* The topmost of its owner's other windows, a tool window too (PROVISIONAL: none was tried). */
static const GuiWindow *beside(GuiWindows *windows, const GuiWindow *going, gui_usable_fn usable)
{
    for (uint32_t depth = 0; depth < windows->order_len; depth++) {
        const GuiWindow *window = gui_window_at_depth(windows, depth);

        if (window != going && window->owner_hwnd == going->owner_hwnd && usable(window)) {
            return window;
        }
    }

    return NULL;
}

static const GuiWindow *after_minimized(Walk *walk, const GuiWindow *previous)
{
    const GuiWindow *found;

    if (previous != NULL && previous != walk->going && walk->usable(previous) &&
        (previous->style & WS_MINIMIZE) == 0 && previous->owner_tid == walk->going->owner_tid) {
        return previous;
    }

    walk->takes_owners = true;
    found = walk_round(walk, below_the_band(walk->windows));
    if (found == NULL) {
        walk->takes_icons = true;
        walk->takes_tools = true;
        found = walk_round(walk, 0);
    }

    return found;
}

const GuiWindow *gui_next_active(GuiWindows *windows, const GuiWindow *going,
                                 const GuiWindow *previous, gui_leaves_t leaves,
                                 gui_usable_fn usable)
{
    Walk walk = {.windows = windows, .going = going, .usable = usable};
    const GuiWindow *owner =
        going->owner_hwnd != 0 ? gui_window_find(windows, going->owner_hwnd) : NULL;
    bool popup = (going->style & WS_POPUP) != 0;
    const GuiWindow *found = NULL;

    if (leaves == GuiLeavesMinimized) {
        return after_minimized(&walk, previous);
    }
    if (popup && owner != NULL && usable(owner)) {
        return owner;
    }
    if (previous != NULL && previous != going && usable(previous)) {
        return previous;
    }
    if (!popup && owner != NULL) {
        found = beside(windows, going, usable);
    }

    uint32_t from = leaves == GuiLeavesDestroyed ? below_its_owners(windows, going)
                    : gui_window_topmost(going)  ? 0
                                                 : below_the_band(windows);

    walk.takes_icons = true;
    if (found == NULL) {
        found = walk_round(&walk, from);
    }
    /* Its owners come before the tool windows (PROVISIONAL: one case alone tells them apart). */
    if (found == NULL) {
        walk.takes_owners = true;
        found = walk_round(&walk, from);
    }
    if (found == NULL) {
        walk.takes_tools = true;
        found = walk_round(&walk, from);
    }

    return found;
}
