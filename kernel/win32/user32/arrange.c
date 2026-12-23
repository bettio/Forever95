/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * CascadeWindows, TileWindows and ArrangeIconicWindows on the desktop or a
 * parent, as TASKMAN's Windows menu calls them and Q80SHL's arrange phase
 * measured them on Windows 95, and Q41MDIB for an MDI client's. Where
 * each window goes is gui_arrange's; which windows go, and how, is here.
 */

#include "user32.h"

#include "gui_arrange.h"
#include "gui_screen.h"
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
 * or a disabled one the flags skip, stays where it is and takes no place, and
 * so does one with no caption, a tool window, one above all others or, on the
 * desktop, one off the screen; one with no sizing border keeps its size
 * (Q80SHL arrange; the rest PROVISIONAL). A maximized one of the caller's is
 * restored where it was and takes a place. Another thread's goes to its place,
 * for that thread restores it before it places it (ADR-728).
 */
static void sort(const GuiCall *call, Arrangement *set, uint32_t flags, bool on_desktop)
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
            (window->style & WS_CAPTION) != WS_CAPTION ||
            (window->ex_style & (WS_EX_TOPMOST | WS_EX_TOOLWINDOW)) != 0 ||
            (on_desktop &&
             gui_rect_is_empty(gui_rect_intersect(window->window, gui_screen_rect()))) ||
            ((flags & MDITILE_SKIPDISABLED) != 0 && (window->style & WS_DISABLED) != 0)) {
            continue;
        }
        if ((window->style & WS_MAXIMIZE) != 0 && window->owner_tid == call->context.tid) {
            slot->kind = GuiArrangeRestored;
        } else if ((window->style & WS_THICKFRAME) == 0) {
            slot->kind = GuiArrangeMoved;
        } else {
            slot->kind = GuiArrangeSized;
        }
    }
}

/* A parent's client, the room of the scroll bars it shows with it. */
static RECT whole_client(const GuiWindow *holder)
{
    int32_t width = holder->client.right - holder->client.left;
    int32_t height = holder->client.bottom - holder->client.top;

    if ((holder->style & WS_VSCROLL) != 0) {
        width += GUI_SCROLL_SIZE;
    }
    if ((holder->style & WS_HSCROLL) != 0) {
        height += GUI_SCROLL_SIZE;
    }

    return (RECT) {0, 0, width, height};
}

/*
 * Where the windows go: the rectangle given, in the parent's client, or the
 * whole of it less one row of minimized windows when one of its windows is
 * minimized there, which are put in their places first (Q80SHL arrange:
 * 640x456 on the screen, 412x269 in a client); the desktop's being its work
 * area, where none are when a shell hides them.
 */
static bool area_of(const GuiCall *call, uint32_t parent, uint32_t rect_address, RECT *area_out,
                    POINT *origin_out)
{
    User32Desktop *state = user32_desktop();
    const GuiWindow *holder = desktop(parent) ? NULL : user32_window(parent);

    *origin_out = (POINT) {0, 0};
    if (!desktop(parent) && holder == NULL) {
        return false;
    }
    if (rect_address != 0) {
        if (holder != NULL) {
            *origin_out = (POINT) {holder->client.left, holder->client.top};
        }
        return process_copy_in(area_out, (const void *) (uintptr_t) rect_address, sizeof(RECT));
    }

    bool hidden = desktop(parent) && (state->minimized_arrange & USER32_ARW_HIDE) != 0;
    bool any_minimized = !hidden && user32_arrange_icons(call, parent) != 0;

    *area_out = state->work_area;
    if (!desktop(parent)) {
        holder = user32_window(parent);
        if (holder == NULL) {
            return false;
        }
        *area_out = whole_client(holder);
        *origin_out = (POINT) {holder->client.left, holder->client.top};
    }
    if (any_minimized) {
        area_out->bottom -= GUI_MINIMIZED_HEIGHT;
    }

    return true;
}

/*
 * A parent's children placed as EndDeferWindowPos places them, all asked,
 * then all drawn, then all told (Q41MDIB, tile_v, tilewin and cascade:
 * 0x114: their pixels are not taken along), a cascade's from the bottom of
 * the order up; as many at once as a deferral holds.
 */
static void place_together(const GuiCall *call, const Arrangement *set, bool from_bottom)
{
    GuiDefers *defers = &user32_desktop()->defers;
    uint32_t next = 0;

    for (uint32_t each = 0; each < set->count; each++) {
        if (set->slot[each].kind == GuiArrangeRestored) {
            user32_restore_window(call, set->hwnd[each]);
        }
    }

    while (next < set->count) {
        GuiDefer *defer = gui_defer_begin(defers, call->context.pid, call->context.tid);

        if (defer == NULL) {
            return;
        }
        for (; next < set->count; next++) {
            uint32_t index = from_bottom ? set->count - 1U - next : next;
            const GuiArrangeSlot *slot = &set->slot[index];
            GuiDeferEntry entry = {
                .hwnd = set->hwnd[index],
                .x = slot->rect.left,
                .y = slot->rect.top,
                .cx = slot->rect.right - slot->rect.left,
                .cy = slot->rect.bottom - slot->rect.top,
                .flags = SWP_NOCOPYBITS | SWP_NOACTIVATE | SWP_NOZORDER |
                         (slot->kind == GuiArrangeMoved ? SWP_NOSIZE : 0U),
            };

            if ((slot->kind == GuiArrangeSized || slot->kind == GuiArrangeMoved) &&
                !gui_defer_add(defer, &entry)) {
                break;
            }
        }
        user32_place_deferred(call, gui_defer_index(defers, defer), defer->entries, defer->count);
        gui_defer_free(defers, defer);
    }
}

/*
 * Another thread's window left for that thread to restore, if it is
 * maximized, and to place: a program may keep its window within a buffer it
 * draws into, and has to hear of a size before it draws again.
 */
static void hand_over(GuiWindow *window, const GuiArrangeSlot *slot, RECT placed)
{
    GuiHanded handed = {
        .command = (window->style & WS_MAXIMIZE) != 0 ? SW_SHOWNOACTIVATE + 1U : 0U,
        .flags = SWP_NOCOPYBITS | SWP_NOACTIVATE | SWP_NOZORDER |
                 (slot->kind == GuiArrangeMoved ? SWP_NOSIZE : 0U),
        .placed = placed,
    };

    user32_hand_placement(window, &handed);
}

/* The desktop's windows placed as the arrangement says, the maximized ones restored first. */
static void place(const GuiCall *call, const Arrangement *set, POINT origin)
{
    for (uint32_t index = 0; index < set->count; index++) {
        const GuiArrangeSlot *slot = &set->slot[index];
        GuiWindow *window = user32_window(set->hwnd[index]);
        RECT placed = gui_rect_offset(slot->rect, origin.x, origin.y);

        if (window == NULL || slot->kind == GuiArrangeLeft) {
            continue;
        }
        if (window->owner_tid != call->context.tid) {
            hand_over(window, slot, placed);
        } else if (slot->kind == GuiArrangeRestored) {
            user32_restore_window(call, set->hwnd[index]);
        } else {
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

static uint32_t arranged(const GuiCall *call, uint32_t parent, uint32_t how, uint32_t rect,
                         uint32_t count, uint32_t kids, bool tiled)
{
    static Arrangement set;
    RECT area;
    POINT origin;

    if (!area_of(call, parent, rect, &area, &origin)) {
        return 0;
    }

    gather(&set, parent, count, kids);
    sort(call, &set, how, desktop(parent));
    to_area(&set, origin);

    uint32_t placed =
        tiled ? gui_arrange_tile(area, (how & MDITILE_HORIZONTAL) != 0, set.slot, set.count)
              : gui_arrange_cascade(area, set.slot, set.count);

    if (desktop(parent)) {
        place(call, &set, origin);
    } else {
        place_together(call, &set, !tiled);
    }

    return placed;
}

uint32_t user32_arrange_children(const GuiCall *call, uint32_t hwnd, uint32_t how, bool tiled)
{
    return arranged(call, hwnd, how, 0, 0, 0, tiled);
}

static WORD arrange(DWORD hwndParent, UINT wHow, DWORD lpRect, UINT cKids, DWORD lpKids, bool tiled)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    uint32_t placed = arranged(&call, hwndParent, wHow, lpRect, cKids, lpKids, tiled);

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

/* Its place in the parent's client, or on the screen. */
static POINT place_of(uint32_t hwnd, POINT origin)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? (POINT) {window->window.left - origin.x, window->window.top - origin.y}
                          : origin;
}

/*
 * The parent's icons in the order they take their places: by where they lie
 * now, those alike from the top of the stacking order down.
 */
static void gather_icons(Arrangement *set, uint32_t parent, POINT origin, int32_t height)
{
    uint32_t count = 0;

    gather(set, parent, 0, 0);
    for (uint32_t index = 0; index < set->count; index++) {
        uint32_t hwnd = set->hwnd[index];
        const GuiWindow *window = user32_window(hwnd);

        if (window == NULL || !window->visible || (window->style & WS_MINIMIZE) == 0) {
            continue;
        }

        uint32_t at = count++;

        while (at != 0 && gui_arrange_icon_first(place_of(hwnd, origin),
                                                 place_of(set->hwnd[at - 1U], origin), height)) {
            set->hwnd[at] = set->hwnd[at - 1U];
            at--;
        }
        set->hwnd[at] = hwnd;
    }
    set->count = count;
}

/*
 * The minimized windows of the desktop or a parent are put back in the places
 * from the bottom left, all of them asked, then drawn, then told; the answer
 * is how many there are (Q41MDIB arrange: 0x114 for each, and 2 for two).
 * WM_MDIICONARRANGE and ArrangeIconicWindows do it alike.
 */
uint32_t user32_arrange_icons(const GuiCall *call, uint32_t hwnd)
{
    static Arrangement set;
    const GuiWindow *holder = desktop(hwnd) ? NULL : user32_window(hwnd);
    RECT area = user32_desktop()->work_area;
    POINT origin = {0, 0};

    if (holder != NULL) {
        area = whole_client(holder);
        origin = (POINT) {holder->client.left, holder->client.top};
    } else if (!desktop(hwnd)) {
        return 0;
    }

    gather_icons(&set, hwnd, origin, area.bottom);
    for (uint32_t index = 0; index < set.count; index++) {
        POINT at = gui_arrange_icon_place(area, index);

        user32_window(set.hwnd[index])->minimized_at = at;
        set.slot[index] = (GuiArrangeSlot) {
            GuiArrangeSized, {at.x, at.y, at.x + GUI_MINIMIZED_WIDTH, at.y + GUI_MINIMIZED_HEIGHT}};
    }

    uint32_t count = set.count;

    if (holder != NULL) {
        place_together(call, &set, false);
    } else {
        place(call, &set, (POINT) {0, 0});
    }

    return count;
}

/* How many of the desktop's windows are icons a shell keeps out of sight. */
static uint32_t hidden_icons(void)
{
    const GuiWindow *window;
    uint32_t count = 0;

    for (uint32_t depth = 0;
         (window = gui_window_at_depth(&user32_desktop()->windows, depth)) != NULL; depth++) {
        if (window->visible && (window->style & WS_MINIMIZE) != 0) {
            count++;
        }
    }

    return count;
}

/*
 * With minimized windows hidden, the desktop's are left where they are and
 * counted: 0, 1 and 2 for none, one and two (Q83TRAY, under Explorer; the
 * count past two is PROVISIONAL). Otherwise the desktop's are put back as a
 * parent's are (PROVISIONAL for what each is told: Q80RISK skipped it,
 * Program Manager being an icon).
 */
UINT WINAPI u32_ArrangeIconicWindows(DWORD hWnd)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpMoveWindow);

    bool hidden = desktop(hWnd) && (user32_desktop()->minimized_arrange & USER32_ARW_HIDE) != 0;
    UINT answer = hidden ? hidden_icons() : user32_arrange_icons(&call, hWnd);

    gui_gateway_leave(&call);

    return answer;
}
