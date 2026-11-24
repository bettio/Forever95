/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CascadeWindows, TileWindows and ArrangeIconicWindows on the desktop or a
 * parent, as TASKMAN's Windows menu calls them and Q80SHL's arrange phase
 * measured them on Windows 95 (an MDI client's own rules are U5's). Where
 * each window goes is gui_arrange's; which windows go, and how, is here.
 */

#include "user32.h"

#include "gui_arrange.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

#define MDITILE_HORIZONTAL 0x0001U
#define MDITILE_SKIPDISABLED 0x0002U

/* As many windows as one desktop holds. */
#define ARRANGE_CAPACITY GUI_WINDOW_CAPACITY

typedef struct
{
    uint32_t hwnd[ARRANGE_CAPACITY];
    GuiArrangeSlot slot[ARRANGE_CAPACITY];
    uint32_t count;
} Arrangement;

static bool desktop(uint32_t parent)
{
    return parent == 0 || parent == USER32_DESKTOP_WINDOW;
}

static void add(Arrangement *set, uint32_t hwnd)
{
    if (set->count < ARRANGE_CAPACITY) {
        set->hwnd[set->count++] = hwnd;
    }
}

/*
 * The windows the program named, or else the parent's children, the
 * desktop's being every top-level window, from the top of the order down.
 */
static void gather(Arrangement *set, uint32_t parent, uint32_t count, uint32_t kids)
{
    GuiWindows *windows = &user32_desktop()->windows;

    set->count = 0;
    if (kids != 0) {
        for (uint32_t index = 0; index < count && index < ARRANGE_CAPACITY; index++) {
            uint32_t hwnd = 0;

            if (!process_copy_in(&hwnd, (const void *) (uintptr_t) (kids + 4 * index),
                                 sizeof(hwnd))) {
                break;
            }
            add(set, hwnd);
        }
        return;
    }

    const GuiWindow *holder = desktop(parent) ? NULL : user32_window(parent);

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = holder != NULL ? gui_window_child_at(windows, holder, depth)
                                                 : gui_window_at_depth(windows, depth);

        if (window == NULL) {
            return;
        }
        add(set, window->hwnd);
    }
}

/*
 * What a window of the set is to the arrangement: a minimized or hidden one,
 * or a disabled one the flags skip, stays where it is and takes no place; a
 * maximized one is restored where it was and takes a place; one with no
 * sizing border keeps its size (Q80SHL arrange).
 */
static void sort(Arrangement *set, uint32_t flags)
{
    for (uint32_t index = 0; index < set->count; index++) {
        const GuiWindow *window = user32_window(set->hwnd[index]);
        GuiArrangeSlot *slot = &set->slot[index];

        slot->kind = GuiArrangeLeft;
        if (window == NULL) {
            continue;
        }
        slot->rect = window->window;
        if (!window->visible || (window->style & WS_MINIMIZE) != 0 ||
            ((flags & MDITILE_SKIPDISABLED) != 0 && (window->style & WS_DISABLED) != 0)) {
            continue;
        }
        if ((window->style & WS_MAXIMIZE) != 0) {
            slot->kind = GuiArrangeRestored;
        } else if ((window->style & WS_THICKFRAME) == 0) {
            slot->kind = GuiArrangeMoved;
        } else {
            slot->kind = GuiArrangeSized;
        }
    }
}

/*
 * Where the windows go: the rectangle given, in the parent's client, or the
 * whole of it less one row of minimized windows when one of its windows is
 * minimized there (Q80SHL arrange: 640x456 on the screen, 412x269 in a
 * client; PROVISIONAL when none is); the desktop's being its work area.
 */
static bool area_of(uint32_t parent, uint32_t rect_address, RECT *area_out, POINT *origin_out)
{
    User32Desktop *state = user32_desktop();
    GuiWindows *windows = &state->windows;
    const GuiWindow *holder = desktop(parent) ? NULL : user32_window(parent);
    RECT whole = state->work_area;

    *origin_out = (POINT) {0, 0};
    if (holder != NULL) {
        *origin_out = (POINT) {holder->client.left, holder->client.top};
        whole = (RECT) {0, 0, holder->client.right - holder->client.left,
                        holder->client.bottom - holder->client.top};
    } else if (!desktop(parent)) {
        return false;
    }

    if (rect_address != 0) {
        return process_copy_in(area_out, (const void *) (uintptr_t) rect_address, sizeof(RECT));
    }

    bool any_minimized = false;

    for (uint32_t depth = 0;; depth++) {
        const GuiWindow *window = holder != NULL ? gui_window_child_at(windows, holder, depth)
                                                 : gui_window_at_depth(windows, depth);

        if (window == NULL) {
            break;
        }
        any_minimized = any_minimized || (window->visible && (window->style & WS_MINIMIZE) != 0);
    }
    if (any_minimized && (holder != NULL || (state->minimized_arrange & USER32_ARW_HIDE) == 0)) {
        whole.bottom -= GUI_MINIMIZED_HEIGHT;
    }
    *area_out = whole;

    return true;
}

/* Every window placed as the arrangement says, the maximized ones restored first. */
static void place(const GuiCall *call, Arrangement *set, POINT origin)
{
    for (uint32_t index = 0; index < set->count; index++) {
        const GuiArrangeSlot *slot = &set->slot[index];
        RECT placed = gui_rect_offset(slot->rect, origin.x, origin.y);

        if (slot->kind == GuiArrangeRestored) {
            user32_restore_window(call, set->hwnd[index]);
        } else if (slot->kind == GuiArrangeSized || slot->kind == GuiArrangeMoved) {
            user32_place_window(call, set->hwnd[index], placed, SWP_NOZORDER | SWP_NOACTIVATE);
        }
    }
}

/* The windows' own rectangles in the area's coordinates, for the layouts to keep sizes from. */
static void to_area(Arrangement *set, POINT origin)
{
    for (uint32_t index = 0; index < set->count; index++) {
        set->slot[index].rect = gui_rect_offset(set->slot[index].rect, -origin.x, -origin.y);
    }
}

static WORD arrange(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids, bool tiled)
{
    static Arrangement set;
    GuiCall call;
    RECT area;
    POINT origin;
    uint32_t placed = 0;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    if (area_of(hwndParent, lpRect, &area, &origin)) {
        gather(&set, hwndParent, cKids, lpKids);
        sort(&set, wHow);
        to_area(&set, origin);
        placed = tiled
                     ? gui_arrange_tile(area, (wHow & MDITILE_HORIZONTAL) != 0, set.slot, set.count)
                     : gui_arrange_cascade(area, set.slot, set.count);
        place(&call, &set, origin);
    }

    gui_gateway_leave(&call);

    return (WORD) placed;
}

/*
 * The list's windows, or the parent's, a step apart from the area's corner,
 * the last first; the answer is how many took a place, and the last error is
 * untouched (Q80SHL arrange: cas, casr, cassk, pcas).
 */
WORD WINAPI u32_CascadeWindows(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids)
{
    return arrange(hwndParent, wHow, lpRect, cKids, lpKids, false);
}

/* In columns, then rows; MDITILE_VERTICAL and MDITILE_HORIZONTAL alike for four (Q80SHL arrange).
 */
WORD WINAPI u32_TileWindows(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids)
{
    return arrange(hwndParent, wHow, lpRect, cKids, lpKids, true);
}

/* A minimized window put in the first place the others leave free, as if minimized now. */
static void replace_minimized(const GuiCall *call, uint32_t hwnd, const GuiWindow *holder)
{
    GuiWindows *windows = &user32_desktop()->windows;
    GuiWindow *window = user32_window(hwnd);
    RECT placed;

    if (window == NULL) {
        return;
    }
    window->minimized_at = (POINT) {-1, -1};
    if (holder != NULL) {
        RECT client = holder->client;
        POINT place = gui_window_child_icon_place(windows, holder, client.right - client.left,
                                                  client.bottom - client.top, window);

        window->minimized_at = place;
        placed = (RECT) {client.left + place.x, client.top + place.y,
                         client.left + place.x + GUI_MINIMIZED_WIDTH,
                         client.top + place.y + GUI_MINIMIZED_HEIGHT};
    } else {
        POINT place = gui_window_icon_place(windows, user32_desktop()->work_area, window);

        window->minimized_at = place;
        placed = (RECT) {place.x, place.y, place.x + GUI_MINIMIZED_WIDTH,
                         place.y + GUI_MINIMIZED_HEIGHT};
    }
    /*
     * Moved only, its size kept: what Windows 95 tells WM_WINDOWPOSCHANGING
     * here was not measured (PROVISIONAL, B5).
     */
    user32_place_window(call, hwnd, placed, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/*
 * The minimized windows of the desktop or a parent put back in the places
 * from the bottom left, in the order they stand, the answer the height of a
 * row of them, or 0 with none (PROVISIONAL: Q80RISK skipped it, Program
 * Manager being an icon). Under a shell that hides them nothing moves.
 */
UINT WINAPI u32_ArrangeIconicWindows(DWORD hWnd)
{
    User32Desktop *state = user32_desktop();
    GuiCall call;
    UINT answer = 0;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    const GuiWindow *holder = desktop(hWnd) ? NULL : user32_window(hWnd);

    /*
     * With minimized windows hidden, the desktop's are left where they are
     * and counted: 0, 1 and 2 for none, one and two (Q83TRAY, under Explorer;
     * the count past two is PROVISIONAL).
     */
    if (desktop(hWnd) && (state->minimized_arrange & USER32_ARW_HIDE) != 0) {
        const GuiWindow *window;

        for (uint32_t depth = 0; (window = gui_window_at_depth(&state->windows, depth)) != NULL;
             depth++) {
            if (window->visible && (window->style & WS_MINIMIZE) != 0) {
                answer++;
            }
        }
    }

    if (holder != NULL || (desktop(hWnd) && (state->minimized_arrange & USER32_ARW_HIDE) == 0)) {
        static Arrangement set;

        gather(&set, hWnd, 0, 0);
        for (uint32_t index = 0; index < set.count; index++) {
            GuiWindow *window = user32_window(set.hwnd[index]);

            if (window != NULL && window->visible && (window->style & WS_MINIMIZE) != 0) {
                replace_minimized(&call, set.hwnd[index], holder);
                answer = GUI_MINIMIZED_HEIGHT;
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}
