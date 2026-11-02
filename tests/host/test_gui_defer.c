/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_defer.h"
#include "user32_abi.h"

static GuiDefers defers;

static GuiDeferEntry entry(uint32_t hwnd, int32_t x, int32_t y, int32_t cx, int32_t cy,
                           uint32_t flags)
{
    GuiDeferEntry made = {hwnd, 0, x, y, cx, cy, flags};

    return made;
}

static void test_defer_handles(void)
{
    gui_defers_init(&defers);

    GuiDefer *first = gui_defer_begin(&defers, 1, 10);
    GuiDefer *second = gui_defer_begin(&defers, 1, 10);

    host_expect("two open", first != NULL && second != NULL && first != second);
    host_expect("found by handle", gui_defer_find(&defers, first->handle) == first);
    host_expect("handles are odd, past the menus' range",
                (first->handle & 0xFFFFU) >= 0x1800U && (first->handle & 3U) == 1U);
    host_expect("a window's handle names none", gui_defer_find(&defers, 0x282U) == NULL);

    uint32_t gone = first->handle;

    gui_defer_free(&defers, first);
    host_expect("a freed handle names nothing", gui_defer_find(&defers, gone) == NULL);
    host_expect("one left", gui_defers_live(&defers) == 1);
    host_expect("released with its process",
                gui_defers_release(&defers, 1) == 1 && gui_defers_live(&defers) == 0);

    for (uint32_t index = 0; index < GUI_DEFER_CAPACITY; index++) {
        host_expect("room", gui_defer_begin(&defers, 2, 20) != NULL);
    }
    host_expect("full", gui_defer_begin(&defers, 2, 20) == NULL);
    gui_defers_release(&defers, 2);
}

/* A window named twice keeps both entries, in the order they came (Q31DLGX, defer_merge). */
static void test_defer_entries(void)
{
    gui_defers_init(&defers);

    GuiDefer *defer = gui_defer_begin(&defers, 1, 10);
    GuiDeferEntry move = entry(0x282U, 20, 60, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
    GuiDeferEntry size = entry(0x282U, 0, 0, 30, 25, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);

    host_expect("both added",
                gui_defer_add(defer, &move) && gui_defer_add(defer, &size) && defer->count == 2);
    host_expect("in order, as asked",
                defer->entries[0].x == 20 && defer->entries[0].y == 60 &&
                    defer->entries[0].flags == move.flags && defer->entries[1].cx == 30 &&
                    defer->entries[1].cy == 25 && defer->entries[1].flags == size.flags);
    host_expect("its record", gui_defer_index(&defers, defer) < GUI_DEFER_CAPACITY);

    defer->ending = true;
    host_expect("nothing added while applied", !gui_defer_add(defer, &move));
    defer->ending = false;
    for (uint32_t index = defer->count; index < GUI_DEFER_ENTRIES; index++) {
        gui_defer_add(defer, &move);
    }
    host_expect("full", !gui_defer_add(defer, &size) && defer->count == GUI_DEFER_ENTRIES);
    gui_defer_free(&defers, defer);
}

void test_gui_defer(void)
{
    test_defer_handles();
    test_defer_entries();
}
