/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELL32 #184 ArrangeWindows, which Windows 95 exports by ordinal only and
 * TASKMAN's Windows > Arrange calls: its windows laid out side by side
 * (gui_arrange_layout), every one that can be sized put in its place.
 */

#include "shell32.h"

#include "gui_arrange.h"
#include "gui_gateway.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

#define ARRANGE_CAPACITY GUI_WINDOW_CAPACITY

typedef struct
{
    uint32_t hwnd[ARRANGE_CAPACITY];
    GuiArrangeEntry entry[ARRANGE_CAPACITY];
    uint32_t count;
} Arranged;

/*
 * A window that takes part: shown, not minimized, not a popup (PROVISIONAL);
 * a maximized one is restored first and takes part where that put it.
 */
static void take(const GuiCall *call, Arranged *set, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || !window->visible || (window->style & WS_MINIMIZE) != 0 ||
        (window->style & WS_POPUP) != 0 || set->count == ARRANGE_CAPACITY) {
        return;
    }
    if ((window->style & WS_MAXIMIZE) != 0) {
        user32_restore_window(call, hwnd);
        window = user32_window(hwnd);
        if (window == NULL) {
            return;
        }
    }

    memset(&set->entry[set->count], 0, sizeof(set->entry[set->count]));
    set->hwnd[set->count] = hwnd;
    set->entry[set->count].rect = window->window;
    set->count++;
}

/*
 * The windows named, or else the parent's children from the top of the order
 * down, each in its place on the screen. The area is the rectangle given,
 * the desktop's work area, or the parent's client rectangle at 0,0: Windows
 * 95 measures the children on the screen against it, and puts them where the
 * two meet, so a parent's children land as far in as the parent's client is
 * (Q80SHL arrange: paw, its client 104 pixels in, cut at 189).
 */
WORD WINAPI sh32_ArrangeWindows(DWORD hwndParent, DWORD wFlags, DWORD lpRect, DWORD cKids,
                                DWORD lpKids)
{
    static Arranged set;
    GuiCall call;
    RECT area;
    bool given = lpRect != 0;

    (void) wFlags;

    if (given && !process_copy_in(&area, (const void *) (uintptr_t) lpRect, sizeof(area))) {
        return 0;
    }

    gui_gateway_enter(&call, GuiOpMoveWindow);

    User32Desktop *state = user32_desktop();
    GuiWindows *windows = &state->windows;
    const GuiWindow *parent =
        hwndParent != 0 && hwndParent != USER32_DESKTOP_WINDOW ? user32_window(hwndParent) : NULL;
    POINT origin = {0, 0};

    if (!given) {
        area = state->work_area;
        if (parent != NULL) {
            area = (RECT) {0, 0, parent->client.right - parent->client.left,
                           parent->client.bottom - parent->client.top};
        }
    }
    if (parent != NULL) {
        origin = (POINT) {parent->client.left, parent->client.top};
    }

    set.count = 0;
    if (lpKids != 0) {
        for (uint32_t index = 0; index < (cKids & 0xFFFFU); index++) {
            uint32_t hwnd = 0;

            if (!process_copy_in(&hwnd, (const void *) (uintptr_t) (lpKids + 4 * index),
                                 sizeof(hwnd))) {
                break;
            }
            take(&call, &set, hwnd);
        }
    } else {
        for (uint32_t depth = 0;; depth++) {
            const GuiWindow *window = parent != NULL ? gui_window_child_at(windows, parent, depth)
                                                     : gui_window_at_depth(windows, depth);

            if (window == NULL) {
                break;
            }
            take(&call, &set, window->hwnd);
        }
    }

    gui_arrange_layout(set.entry, set.count, area);

    /* Its places are where a child's SetWindowPos takes them: in the parent's client. */
    for (uint32_t index = 0; index < set.count; index++) {
        const GuiWindow *window = user32_window(set.hwnd[index]);

        if (window != NULL && (window->style & WS_THICKFRAME) != 0) {
            user32_place_window(&call, set.hwnd[index],
                                gui_rect_offset(set.entry[index].rect, origin.x, origin.y),
                                SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }

    gui_gateway_leave(&call);

    return (WORD) set.count;
}
