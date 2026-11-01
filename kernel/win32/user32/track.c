/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_frame.h"
#include "libk.h"
#include "process.h"
#include "user32_internal.h"

/*
 * DefWindowProcA's modal loops (ADR-095): a window moved or sized with the
 * mouse. Each takes the capture and then the pointer's records from the
 * system's queue itself, one at a time, blocking while none waits; nothing
 * else is handed out while it runs, not even what was posted meanwhile
 * (Q15NCWIN, move). Like Windows 95's, a loop follows where the pointer is
 * rather than where each record says it was, so a drag queued whole comes
 * to one step, and it ends at the release.
 *
 * The window is not moved while it is dragged: an outline follows the
 * pointer, and the window goes there, once, when the button is let go, as
 * Windows 95 did unless its Plus! pack said otherwise.
 */

#define WM_SIZING 0x0214U
#define WM_MOVING 0x0216U
#define WM_ENTERSIZEMOVE 0x0231U
#define WM_EXITSIZEMOVE 0x0232U

#define SWP_TO_TOP (SWP_NOSIZE | SWP_NOMOVE)

static POINT point_of(uint32_t lparam)
{
    POINT point = {(int16_t) (lparam & 0xFFFFU), (int16_t) (lparam >> 16)};

    return point;
}

static POINT pointer_now(void)
{
    const GuiPointer *pointer = &user32_desktop()->pointer;
    POINT point = {pointer->x, pointer->y};

    return point;
}

static bool same_rect(RECT a, RECT b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

/* The loop holds the capture quietly: no window had it to be told it went. */
static void hold_capture(uint32_t hwnd)
{
    user32_desktop()->capture = hwnd;
}

/* The next record for the loop, waiting for one; false when the window is gone. */
static bool next_input(const GuiCall *call, uint32_t hwnd, GuiInputRecord *record, bool *escape)
{
    for (;;) {
        if (user32_window(hwnd) == NULL) {
            return false;
        }
        if (user32_take_tracked_input(record, escape)) {
            return true;
        }
        user32_wait_for_input(call);
    }
}

/* A rectangle the program is told about in a message, and may change. */
static RECT ask_rect(const GuiCall *call, uint32_t hwnd, uint32_t message, uint32_t wparam,
                     RECT rect)
{
    uint32_t address = 0;
    RECT answered;

    if (!user32_send_with(call, hwnd, message, wparam, &rect, sizeof(rect), &address, NULL) ||
        !process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        return rect;
    }

    return answered;
}

static MINMAXINFO ask_limits(const GuiCall *call, uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);
    MINMAXINFO limits = gui_frame_minmax(window != NULL ? window->style : 0);
    MINMAXINFO answered;
    uint32_t address = 0;

    if (user32_send_with(call, hwnd, WM_GETMINMAXINFO, 0, &limits, sizeof(limits), &address,
                         NULL) &&
        process_copy_in(&answered, (const void *) (uintptr_t) address, sizeof(answered))) {
        return answered;
    }

    return limits;
}

/*
 * The window is not dragged until the pointer moves with the button down:
 * released where it was pressed, the window is only brought to the top
 * (Q15NCWIN, move_still). Either way the capture goes.
 */
static bool wait_for_drag(const GuiCall *call, uint32_t hwnd, POINT start)
{
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (;;) {
        if (!next_input(call, hwnd, &record, &escape)) {
            return false;
        }

        POINT now = pointer_now();

        if (escape || record.message == WM_LBUTTONUP) {
            user32_release_capture(call);
            return false;
        }
        if (now.x != start.x || now.y != start.y) {
            user32_release_capture(call);
            return true;
        }
    }
}

/*
 * SC_MOVE from the mouse: GETMINMAXINFO and ENTERSIZEMOVE, then WM_MOVING
 * each time the outline would move, the first time at once since the
 * pointer has already moved, the program free to change where it
 * goes; at the release the capture goes, the window moves with SWP_NOSIZE,
 * and EXITSIZEMOVE ends it (Q15NCWIN, move). Escape leaves the window where
 * it was (PROVISIONAL: the probe's Escape came after its release).
 */
static void track_move(const GuiCall *call, uint32_t hwnd, POINT start)
{
    if (!wait_for_drag(call, hwnd, start)) {
        const GuiWindow *window = user32_window(hwnd);

        if (window != NULL) {
            user32_place_window(call, hwnd, window->window, SWP_TO_TOP);
        }
        return;
    }

    (void) ask_limits(call, hwnd);
    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    RECT last = original;
    bool cancelled = false;
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (;;) {
        POINT now = pointer_now();
        RECT wanted = gui_rect_offset(original, now.x - start.x, now.y - start.y);

        if (!same_rect(wanted, last)) {
            last = ask_rect(call, hwnd, WM_MOVING, 9, wanted);
            user32_show_outline(last);
        }

        if (!next_input(call, hwnd, &record, &escape)) {
            user32_hide_outline();
            return;
        }
        if (escape) {
            cancelled = true;
            break;
        }
        if (record.message == WM_LBUTTONUP) {
            break;
        }
    }

    user32_hide_outline();
    user32_release_capture(call);
    if (!cancelled && !same_rect(last, original)) {
        user32_place_window(call, hwnd, last, SWP_NOSIZE);
    }
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

static int32_t clamp(int32_t value, int32_t low, int32_t high)
{
    return value < low ? low : value > high ? high : value;
}

/*
 * The edges SC_SIZE names follow the pointer; the size stays within the
 * track limits, the edge that did not move holding still.
 */
static RECT resized(RECT original, uint32_t edge, int32_t dx, int32_t dy, const MINMAXINFO *limits)
{
    bool left = edge == WMSZ_LEFT || edge == WMSZ_TOPLEFT || edge == WMSZ_BOTTOMLEFT;
    bool right = edge == WMSZ_RIGHT || edge == WMSZ_TOPRIGHT || edge == WMSZ_BOTTOMRIGHT;
    bool top = edge == WMSZ_TOP || edge == WMSZ_TOPLEFT || edge == WMSZ_TOPRIGHT;
    bool bottom = edge == WMSZ_BOTTOM || edge == WMSZ_BOTTOMLEFT || edge == WMSZ_BOTTOMRIGHT;
    RECT rect = original;

    rect.left += left ? dx : 0;
    rect.right += right ? dx : 0;
    rect.top += top ? dy : 0;
    rect.bottom += bottom ? dy : 0;

    int32_t width =
        clamp(rect.right - rect.left, limits->ptMinTrackSize.x, limits->ptMaxTrackSize.x);
    int32_t height =
        clamp(rect.bottom - rect.top, limits->ptMinTrackSize.y, limits->ptMaxTrackSize.y);

    if (left) {
        rect.left = rect.right - width;
    } else {
        rect.right = rect.left + width;
    }
    if (top) {
        rect.top = rect.bottom - height;
    } else {
        rect.bottom = rect.top + height;
    }

    return rect;
}

/*
 * SC_SIZE from the mouse: no wait for a drag, GETMINMAXINFO and
 * ENTERSIZEMOVE, WM_SIZING as it starts, each time the outline would change
 * and once more at the release, then the capture goes, the window takes the
 * new rectangle and EXITSIZEMOVE ends it (Q15NCWIN, size_corner, size_left).
 */
static void track_size(const GuiCall *call, uint32_t hwnd, uint32_t edge, POINT start)
{
    MINMAXINFO limits = ask_limits(call, hwnd);

    user32_send(call, hwnd, WM_ENTERSIZEMOVE, 0, 0, NULL);

    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    RECT original = window->window;
    RECT last = original;
    bool cancelled = false;
    GuiInputRecord record;
    bool escape;

    hold_capture(hwnd);
    for (bool first = true;; first = false) {
        POINT now = pointer_now();
        RECT wanted = resized(original, edge, now.x - start.x, now.y - start.y, &limits);

        if (first || !same_rect(wanted, last)) {
            last = ask_rect(call, hwnd, WM_SIZING, edge, wanted);
            user32_show_outline(last);
        }

        if (!next_input(call, hwnd, &record, &escape)) {
            user32_hide_outline();
            return;
        }
        if (escape) {
            cancelled = true;
            break;
        }
        if (record.message == WM_LBUTTONUP) {
            now = pointer_now();
            last = ask_rect(call, hwnd, WM_SIZING, edge,
                            resized(original, edge, now.x - start.x, now.y - start.y, &limits));
            break;
        }
    }

    user32_hide_outline();
    user32_release_capture(call);
    if (!cancelled) {
        user32_place_window(call, hwnd, last, 0);
    }
    user32_send(call, hwnd, WM_EXITSIZEMOVE, 0, 0, NULL);
}

/*
 * Only a loop entered through an operation that may block can wait for the
 * mouse; the keyboard's SC_MOVE and SC_SIZE, low bits 0, are not built
 * (PROVISIONAL).
 */
bool user32_track_system_command(const GuiCall *call, uint32_t hwnd, uint32_t command,
                                 uint32_t lparam)
{
    uint32_t source = command & ~SC_COMMAND_MASK;

    if (!gui_op_may_block(call->op) || source == 0) {
        return false;
    }

    switch (command & SC_COMMAND_MASK) {
    case SC_MOVE:
        track_move(call, hwnd, point_of(lparam));
        return true;
    case SC_SIZE:
        track_size(call, hwnd, source, point_of(lparam));
        return true;
    default:
        return false;
    }
}

static uint32_t pack(int32_t low, int32_t high)
{
    return ((uint32_t) (uint16_t) low) | ((uint32_t) (uint16_t) high << 16);
}

/* The button is drawn again only when it changes. */
static void push_button(uint32_t hwnd, uint32_t hit)
{
    GuiWindow *window = user32_window(hwnd);

    if (window != NULL && window->caption_pushed != hit) {
        window->caption_pushed = hit;
        user32_paint_caption_buttons(hwnd);
    }
}

/*
 * A caption button held down is pushed while the pointer is over it and
 * raised while it is not; letting go over it is what presses it. Nothing is
 * sent until the capture goes (Q15NCWIN, close_out). What it looks like
 * pushed was not measured (PROVISIONAL); Escape lets it go unpressed.
 */
static bool track_caption_button(const GuiCall *call, uint32_t hwnd, uint32_t hit)
{
    GuiInputRecord record;
    bool escape;
    bool inside = true;

    hold_capture(hwnd);
    push_button(hwnd, hit);
    for (;;) {
        if (!next_input(call, hwnd, &record, &escape)) {
            return false;
        }

        const GuiWindow *window = user32_window(hwnd);
        POINT now = pointer_now();

        inside = !escape && gui_frame_hit_test(window->style, window->window, window->client, now.x,
                                               now.y) == hit;
        push_button(hwnd, inside ? hit : 0);
        if (escape || record.message == WM_LBUTTONUP) {
            break;
        }
    }

    push_button(hwnd, 0);
    user32_release_capture(call);

    return inside;
}

static uint32_t button_command(const GuiWindow *window, uint32_t hit)
{
    switch (hit) {
    case HTCLOSE:
        return SC_CLOSE;
    case HTMINBUTTON:
        return SC_MINIMIZE;
    default:
        return (window->style & WS_MAXIMIZE) != 0 ? SC_RESTORE : SC_MAXIMIZE;
    }
}

/*
 * A press on the caption asks to move the window, and one on a sizing
 * border to size it by that edge, both as WM_SYSCOMMAND with the point
 * (Q15NCWIN); a maximized window does neither (drag_max). A caption button
 * pressed and let go over it asks for what it is for, with the point it
 * was let go at (close, maximize, restore).
 */
void user32_caption_pressed(const GuiCall *call, uint32_t hwnd, uint32_t hit, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    bool maximized = (window->style & WS_MAXIMIZE) != 0;

    if (hit == HTCAPTION && !maximized) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, lparam, NULL);
    } else if (hit >= HTLEFT && hit <= HTBOTTOMRIGHT && !maximized) {
        user32_send(call, hwnd, WM_SYSCOMMAND, SC_SIZE | (hit - HTLEFT + WMSZ_LEFT), lparam, NULL);
    } else if ((hit == HTCLOSE || hit == HTMAXBUTTON || hit == HTMINBUTTON) &&
               gui_op_may_block(call->op) && track_caption_button(call, hwnd, hit)) {
        window = user32_window(hwnd);
        if (window != NULL) {
            POINT now = pointer_now();

            user32_send(call, hwnd, WM_SYSCOMMAND, button_command(window, hit), pack(now.x, now.y),
                        NULL);
        }
    }
}

/*
 * A double click on the caption is a press too: the capture is held until
 * the button is let go, which nothing else is told of, and only then does
 * the window maximize or restore, with the caption's code in the command's
 * low bits (Q23SCROL, dbl_caption). What a drag after the second press does
 * was not measured; it is waited out (PROVISIONAL).
 */
void user32_caption_double_clicked(const GuiCall *call, uint32_t hwnd, uint32_t lparam)
{
    const GuiWindow *window = user32_window(hwnd);

    if (window == NULL || (window->style & WS_MAXIMIZEBOX) == 0) {
        return;
    }
    if (gui_op_may_block(call->op)) {
        GuiInputRecord record;
        bool escape;

        hold_capture(hwnd);
        while (next_input(call, hwnd, &record, &escape) && !escape &&
               record.message != WM_LBUTTONUP) {
        }
        user32_release_capture(call);
    }

    window = user32_window(hwnd);
    if (window != NULL) {
        uint32_t command = (window->style & WS_MAXIMIZE) != 0 ? SC_RESTORE : SC_MAXIMIZE;

        user32_send(call, hwnd, WM_SYSCOMMAND, command | HTCAPTION, lparam, NULL);
    }
}

MINMAXINFO user32_min_max_info(const GuiCall *call, uint32_t hwnd)
{
    return ask_limits(call, hwnd);
}
