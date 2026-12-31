/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_NEXT_ACTIVE_H_
#define _GUI_NEXT_ACTIVE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_window.h"

/* How the active window leaves its place. */
typedef enum
{
    GuiLeavesDestroyed,
    GuiLeavesHidden,
    GuiLeavesMinimized
} gui_leaves_t;

/* Whether a window can be active at all: it is shown and enabled, minimized or not. */
typedef bool (*gui_usable_fn)(const GuiWindow *window);

/**
 * @brief The window that becomes active when the active one goes, as Windows 95
 *        picks it (Q83ACT, Q95ACT2, Q95OWN, Q121ACT), or NULL
 *
 * One that is destroyed or hidden gives its place to
 *  - its owner, if it is a popup;
 *  - else the window that was active before it, minimized or not;
 *  - else another window of its owner's, if it has one and is no popup;
 *  - else the next one down the order, from below it and its owners when it is
 *    destroyed, from the top of its band when it is hidden, and then from the
 *    top. Tool windows and its owners are passed over, a minimized one is not;
 *  - else, in the same way, one of its owners, and after those a tool window:
 *    the shell's desktop is one.
 *
 * One that is minimized gives it to the window that was active before it, if
 * that is of its thread and not minimized; else to the first that is neither
 * minimized nor a tool window, those always on top last; else to the first of
 * all, which is the shell's taskbar.
 *
 * @param going Still in the stacking order, where it was
 * @param previous The window that was active before it, or NULL
 */
const GuiWindow *gui_next_active(GuiWindows *windows, const GuiWindow *going,
                                 const GuiWindow *previous, gui_leaves_t leaves,
                                 gui_usable_fn usable);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_NEXT_ACTIVE_H_ */
