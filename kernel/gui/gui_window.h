/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_WINDOW_H_
#define _GUI_WINDOW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "gui_region.h"
#include "object_pool.h"
#include "user32_abi.h"

/*
 * Top-level windows. An HWND is global: any process may name any window, and
 * each operation decides what a foreign one may do (documents/02 §6.1,
 * Q08SCOPE). It is never a pointer:
 *
 *   bits 31..16  the slot's generation
 *   bits 15..0   0x280 + 4 * slot + 2
 *
 * so it is never a multiple of 4 as every KERNEL32 handle is, never a small
 * number a message argument could hold, as Windows 95's own are not (Q07HANDL
 * saw 0x288), and a destroyed window's HWND names nothing again until its slot
 * has been reused 65536 times (ADR-073).
 */
#define GUI_WINDOW_CAPACITY 64U
#define GUI_WINDOW_TITLE_SIZE 128U

/* Pool type of a window; a later group's DCs and brushes get others. */
#define GUI_OBJECT_WINDOW 1U

typedef struct GuiWindow
{
    uint32_t hwnd;
    uint32_t owner_pid;
    uint32_t owner_tid;
    /* The creating class, as its atom within the owner's classes. */
    uint16_t class_atom;
    uint32_t wndproc;
    uint32_t instance;
    uint32_t style;
    uint32_t ex_style;
    uint32_t background;
    /* Both in screen coordinates. */
    RECT window;
    RECT client;
    char title[GUI_WINDOW_TITLE_SIZE];
    bool visible;
    /* Whether its caption is drawn active: what WM_NCACTIVATE last said. */
    bool active;
    bool destroying;
    /* The update region, in client coordinates, as its bounding box. */
    RECT update;
    bool update_erase;
    /*
     * Part of the frame was uncovered while the window's thread was not the
     * one running, so it could not be told then: its next BeginPaint sends
     * WM_NCPAINT first (Q09EXPOS, child_runs).
     */
    bool frame_dirty;
} GuiWindow;

typedef struct GuiWindows
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_WINDOW_CAPACITY];
    GuiWindow storage[GUI_WINDOW_CAPACITY];
    /*
     * The stacking order of every window, hidden ones included, as slot
     * indices from the top down. It is one order for the whole system: which
     * process owns a window does not change where it sits (ADR-076).
     */
    uint8_t order[GUI_WINDOW_CAPACITY];
    uint32_t order_len;
    /* How many windows CW_USEDEFAULT has placed since the desktop was empty. */
    uint32_t default_placed;
} GuiWindows;

/**
 * @brief Empty the table
 */
void gui_windows_init(GuiWindows *windows);

/**
 * @brief A new, zeroed window owned by a thread of a process
 *
 * It goes on top of the stacking order, as a new top-level window does.
 *
 * @return The window, its hwnd already set, or NULL when the table is full
 */
GuiWindow *gui_window_create(GuiWindows *windows, uint32_t owner_pid, uint32_t owner_tid);

/**
 * @brief The window an HWND names, or NULL
 *
 * NULL for anything that is not a live window's current HWND.
 */
GuiWindow *gui_window_find(GuiWindows *windows, uint32_t hwnd);

/**
 * @brief Destroy a window's record; its HWND names nothing afterwards
 *
 * @return false when the HWND named nothing
 */
bool gui_window_free(GuiWindows *windows, uint32_t hwnd);

/**
 * @brief Destroy every window a process owns, calling nothing in it
 *
 * @return How many there were
 */
uint32_t gui_window_release_owner(GuiWindows *windows, uint32_t owner_pid);

/**
 * @brief The next live window after cursor, in slot order
 *
 * Start with *cursor at 0; NULL when there are no more.
 */
GuiWindow *gui_window_next(GuiWindows *windows, uint32_t *cursor);

/**
 * @brief How many windows exist, in every process together
 */
uint32_t gui_window_live(const GuiWindows *windows);

/**
 * @brief Which place in CW_USEDEFAULT's cascade the window just created takes
 *
 * Windows 95 cascades from the top left for as long as it runs (Q06METR).
 * Here the cascade starts again whenever the new window is the only one, so
 * where a program's first window lands never depends on what ran before it
 * (FOREVER95_CHOICE, ADR-078).
 */
uint32_t gui_window_default_place(GuiWindows *windows);

/**
 * @brief Put a window on top of every other
 */
void gui_window_raise(GuiWindows *windows, const GuiWindow *window);

/**
 * @brief The window at a depth in the stacking order, 0 being the top
 *
 * @return The window, or NULL past the bottom
 */
GuiWindow *gui_window_at_depth(GuiWindows *windows, uint32_t depth);

/**
 * @brief How many windows are above this one, hidden ones included
 */
uint32_t gui_window_depth(const GuiWindows *windows, const GuiWindow *window);

/**
 * @brief What of a window can be seen: its rectangle on the screen, less
 *        every visible window above it
 *
 * Empty for a hidden window. Computed afresh on each call, since any
 * callback may move or destroy what is above.
 *
 * @param screen The screen's rectangle
 */
void gui_window_visible_region(GuiWindows *windows, const GuiWindow *window, RECT screen,
                               GuiRegion *region_out);

/**
 * @brief What of an area the desktop shows: the area on the screen, less
 *        every visible window
 *
 * Where a window went, only this is painted with the desktop's colour; what
 * the windows under it show there, they repaint themselves.
 */
void gui_window_desktop_region(GuiWindows *windows, RECT area, RECT screen, GuiRegion *region_out);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_WINDOW_H_ */
