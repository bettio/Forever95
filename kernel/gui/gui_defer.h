/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_DEFER_H_
#define _GUI_DEFER_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "object_pool.h"

/*
 * Placements gathered by DeferWindowPos and made together at
 * EndDeferWindowPos. A window named twice has two entries, each worked out
 * from where the window was before any of them and made in the order they
 * came, so the last one decides where the window ends (Q31DLGX,
 * defer_merge). Pure: the window system applies the entries.
 */

/* How many deferrals can be open at once, and how many windows each holds (PROVISIONAL). */
#define GUI_DEFER_CAPACITY 4U
#define GUI_DEFER_ENTRIES 32U

#define GUI_OBJECT_DEFER 9U

typedef struct GuiDeferEntry
{
    uint32_t hwnd;
    uint32_t after;
    int32_t x;
    int32_t y;
    int32_t cx;
    int32_t cy;
    uint32_t flags;
} GuiDeferEntry;

typedef struct GuiDefer
{
    uint32_t handle;
    uint32_t owner_pid;
    uint32_t owner_tid;
    /* Set while EndDeferWindowPos applies it, so that nothing adds to it then. */
    bool ending;
    uint32_t count;
    GuiDeferEntry entries[GUI_DEFER_ENTRIES];
} GuiDefer;

typedef struct GuiDefers
{
    ObjectPool pool;
    ObjectPoolSlot slots[GUI_DEFER_CAPACITY];
    GuiDefer storage[GUI_DEFER_CAPACITY];
} GuiDefers;

void gui_defers_init(GuiDefers *defers);

/**
 * @brief An empty deferral for a thread
 *
 * @return NULL when every one is taken
 */
GuiDefer *gui_defer_begin(GuiDefers *defers, uint32_t owner_pid, uint32_t owner_tid);

/**
 * @brief The deferral a handle names, or NULL
 */
GuiDefer *gui_defer_find(GuiDefers *defers, uint32_t handle);

/**
 * @brief A placement added after the others
 *
 * @return false when the deferral is full or being applied
 */
bool gui_defer_add(GuiDefer *defer, const GuiDeferEntry *entry);

/**
 * @brief Which of the GUI_DEFER_CAPACITY records a deferral is, for room kept beside it
 */
uint32_t gui_defer_index(const GuiDefers *defers, const GuiDefer *defer);

/**
 * @brief The deferral given back; its handle names nothing from now on
 */
void gui_defer_free(GuiDefers *defers, GuiDefer *defer);

/**
 * @brief Every deferral of a process given back, for its end
 *
 * @return How many there were
 */
uint32_t gui_defers_release(GuiDefers *defers, uint32_t owner_pid);

/**
 * @brief How many deferrals are open
 */
uint32_t gui_defers_live(const GuiDefers *defers);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_DEFER_H_ */
