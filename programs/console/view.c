/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The console window's procedure. The kernel marks the window for painting
 * whenever what the console shows changes, so all of it is drawn from the
 * console at paint time.
 *
 * The window is the size of its text, the console's columns and rows in
 * cells of the font list's choosing, with its edge, its toolbar and its
 * frame (D2: for a text W by H the window is W + 12 by H + 59, or H + 31
 * without the toolbar). It can be made smaller, and then shows its text's
 * top left; never larger. When the console gets other columns or rows the
 * window follows.
 *
 * While the list's choice is Auto, as it is from the start, the window's
 * size takes the cell instead: the last of the list whose text the size
 * holds (D2).
 */

#include "console_host.h"
#include "view.h"

#define SM_CXVSCROLL 2
#define SM_CYHSCROLL 3

/* A size no window reaches, for a limit that could not be read. */
#define NO_LIMIT 0x7FFF

/* Whether the window's start gave it its cell: until then its sizes are the window system's. */
static BOOL started;

/* Whether the text has had another size since the window was last made to fit it. */
static BOOL outgrown;

int view_edge_top(void)
{
    return console_bar_shown() ? CONSOLE_BAR_HEIGHT : 0;
}

int view_text_width(void)
{
    return render_columns() * fonts_face()->width;
}

int view_text_height(void)
{
    return render_rows() * fonts_face()->height;
}

/*
 * How far a window is let past the work area, on each side: by its frame
 * and the text's edge, so that the text itself stays inside. The largest
 * window is therefore the work area and twice that (D2: 652 by 464 on a
 * work area of 640 by 452, and a window's right and bottom at 646 and 458
 * at most).
 */
static BOOL reach(RECT *limits)
{
    RECT frame = {0, 0, 0, 0};

    if (!SystemParametersInfoA(SPI_GETWORKAREA, 0, limits, 0)) {
        return FALSE;
    }
    AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    limits->left -= frame.right + VIEW_EDGE;
    limits->top -= frame.right + VIEW_EDGE;
    limits->right += frame.right + VIEW_EDGE;
    limits->bottom += frame.right + VIEW_EDGE;

    return TRUE;
}

/* The largest window there is: the work area and what a window may pass it by. */
static FontListSize largest(void)
{
    FontListSize size = {NO_LIMIT, NO_LIMIT};
    RECT limits;

    if (reach(&limits)) {
        size.width = limits.right - limits.left;
        size.height = limits.bottom - limits.top;
    }

    return size;
}

/* What the window has around its text now, and what its scroll bars would take. */
static void frame_now(FontListFrame *frame)
{
    RECT around = {0, 0, 0, 0};

    AdjustWindowRectEx(&around, WS_OVERLAPPEDWINDOW, FALSE, 0);
    frame->columns = render_columns();
    frame->rows = render_rows();
    frame->around.width = around.right - around.left + 2 * VIEW_EDGE;
    frame->around.height = around.bottom - around.top + 2 * VIEW_EDGE + view_edge_top();
    frame->bars.width = GetSystemMetrics(SM_CXVSCROLL);
    frame->bars.height = GetSystemMetrics(SM_CYHSCROLL);
}

/*
 * A text larger than the room it has is cut, and the window is sized as
 * Windows 95's is with its scroll bars (font_list.c). The bars are not drawn
 * yet: the text's right and bottom do not show, and where a bar would be the
 * window's face does.
 */
static SIZE window_in(FontListSize room)
{
    FontListFrame frame;
    FontListSize window;
    SIZE size;

    frame_now(&frame);
    window = font_list_window(font_list_cell(fonts_drawn()), &frame, room);
    size.cx = window.width;
    size.cy = window.height;

    return size;
}

SIZE view_window_size(void)
{
    return window_in(largest());
}

/*
 * The window keeps its place unless its right or its bottom would then be
 * out of reach, and is moved left or up just as far as that takes (D2: from
 * 22,22 the 652 by 259 of 8 x 8 went to -6,22, and 8 x 16's 652 by 459 to
 * -6,-1).
 */
void view_fit(HWND window)
{
    SIZE size = view_window_size();
    RECT frame;
    RECT limits;

    if (!GetWindowRect(window, &frame)) {
        return;
    }
    if (reach(&limits)) {
        if (frame.left > limits.right - size.cx) {
            frame.left = limits.right - size.cx;
        }
        if (frame.top > limits.bottom - size.cy) {
            frame.top = limits.bottom - size.cy;
        }
    }
    SetWindowPos(window, 0, frame.left, frame.top, size.cx, size.cy, SWP_NOZORDER | SWP_NOACTIVATE);
    InvalidateRect(window, 0, TRUE);
}

/*
 * The text got another size, and the window takes it in the cell it is in,
 * moved up where it has to be (D2MODE: 25 rows of 6 x 8 at 66,66 became 50
 * at 66,-1, and stayed there when they were 25 again). A text the largest
 * window cuts gets a smaller cell so under Auto, which goes by the window's
 * size (follow_size): Windows 95 went from 6 x 12 to 6 x 8 for 50 rows on a
 * screen of 480 lines (Q64CON, K11). A maximized window or a minimized one
 * waits until it is neither.
 */
static BOOL follow_text(HWND window)
{
    if (!outgrown || IsIconic(window) || IsZoomed(window)) {
        return FALSE;
    }
    outgrown = FALSE;
    view_fit(window);

    return TRUE;
}

/*
 * A window starts under Auto, and the size the window system gives a new
 * window takes its first cell, as it does for Windows 95's (D2: 6 x 12 from
 * a work area 465 high, 6 x 8 under one lower, a DOS program's window and a
 * console program's alike). The window is then made that cell's, whole even
 * on a work area too small for it (D2: 492 by 259 on work areas down to 232
 * high, and to 320 wide), before it is shown.
 */
void view_start(HWND window)
{
    FontListSize uncut = {NO_LIMIT, NO_LIMIT};
    FontListFrame frame;
    RECT made;
    SIZE size;

    if (GetWindowRect(window, &made)) {
        frame_now(&frame);
        fonts_draw_in(font_list_auto(&frame, font_list_start_room(made.bottom - made.top)));
    }
    size = window_in(uncut);
    SetWindowPos(window, 0, 0, 0, size.cx, size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    started = TRUE;
}

/*
 * The window was given a size: by its frame, by a command of its menu or by
 * another program. Under Auto the size takes the cell, and the window is
 * then that cell's (D2: asked 600 by 400 the window took 7 x 12 and was 572
 * by 359). In a cell the list chose it is no larger than a choice makes it.
 * Windows 95's window changes the size inside the call that asks it; this
 * one is told of another program's call only afterwards, and puts itself
 * right then. A maximized window and a minimized one are left as they are
 * (limit_size).
 */
static void follow_size(HWND window)
{
    FontListFrame frame;
    FontListSize room;
    RECT now;
    SIZE size;

    if (!started || follow_text(window) || IsIconic(window) || IsZoomed(window) ||
        !GetWindowRect(window, &now)) {
        return;
    }
    room.width = now.right - now.left;
    room.height = now.bottom - now.top;
    if (fonts_chosen() == FONT_LIST_AUTO) {
        frame_now(&frame);
        if (fonts_draw_in(font_list_auto(&frame, room))) {
            InvalidateRect(window, 0, TRUE);
        }
    } else {
        FontListSize most = largest();

        if (room.width > most.width) {
            room.width = most.width;
        }
        if (room.height > most.height) {
            room.height = most.height;
        }
    }
    size = window_in(room);
    if (size.cx != now.right - now.left || size.cy != now.bottom - now.top) {
        SetWindowPos(window, 0, 0, 0, size.cx, size.cy, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
}

/*
 * The edge frames what the window shows of its text, and is drawn after it:
 * in a window smaller than its text it covers the text's last pixels there.
 */
static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    int top = view_edge_top();
    RECT edge;
    HDC dc;

    if (render_read()) {
        outgrown = TRUE;
        (void) follow_text(window);
    }
    dc = BeginPaint(window, &paint_info);
    GetClientRect(window, &edge);
    edge.top = top;
    if (edge.right > view_text_width() + 2 * VIEW_EDGE) {
        edge.right = view_text_width() + 2 * VIEW_EDGE;
    }
    if (edge.bottom > top + view_text_height() + 2 * VIEW_EDGE) {
        edge.bottom = top + view_text_height() + 2 * VIEW_EDGE;
    }
    console_bar_paint(window, dc, &paint_info.rcPaint);
    render_text(dc, &paint_info.rcPaint);
    DrawEdge(dc, &edge, EDGE_SUNKEN, BF_RECT);
    EndPaint(window, &paint_info);
    render_cursor(window);
}

/*
 * A window in a cell the list chose is at most the size of its text,
 * maximized too (D2: 6 x 12's 492 by 359 at -4,-4). Under Auto it has the
 * window system's limits: maximized it is the work area's, still in the
 * cell it was in (D2: a window of 12 x 22 under Auto, maximized, was 648 by
 * 460 in 12 x 22. PROVISIONAL: that one sample cannot tell the cell kept
 * from the largest cell taken).
 */
static void limit_size(MINMAXINFO *limits)
{
    SIZE size;

    if (fonts_chosen() == FONT_LIST_AUTO) {
        return;
    }
    size = view_window_size();
    limits->ptMaxSize.x = size.cx;
    limits->ptMaxSize.y = size.cy;
    limits->ptMaxTrackSize = limits->ptMaxSize;
}

/*
 * The band shown or hidden, the window growing or shrinking by its height. A
 * window that held its text whole does so again; one made smaller keeps what
 * it showed of the text.
 */
static void toggle_band(HWND window)
{
    BOOL shown = console_bar_shown();
    SIZE whole = view_window_size();
    RECT frame;
    int height;

    GetWindowRect(window, &frame);
    height = frame.bottom - frame.top;
    console_bar_show(window, !shown);
    if (height == whole.cy) {
        height = view_window_size().cy;
    } else {
        height += shown ? -CONSOLE_BAR_HEIGHT : CONSOLE_BAR_HEIGHT;
    }
    SetWindowPos(window, 0, 0, 0, frame.right - frame.left, height, SWP_NOMOVE | SWP_NOZORDER);
    InvalidateRect(window, 0, TRUE);
}

/* Registered messages start here; none below is asked about. */
#define REGISTERED_FIRST 0xC000U

/* Whether the kernel has said, and the console confirmed, that the console is gone. */
static BOOL gone;

static UINT ended_message(void)
{
    static UINT message;

    if (message == 0) {
        message = RegisterWindowMessageA(CONSOLE_VIEW_ENDED);
    }

    return message;
}

BOOL view_console_gone(void)
{
    return gone;
}

LRESULT WINAPI view_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        paint(window);
        return 0;
    case WM_GETMINMAXINFO:
        limit_size((MINMAXINFO *) lparam);
        return 0;
    case WM_SIZE:
        /* The edge follows the client, so the old one has to go. */
        InvalidateRect(window, 0, FALSE);
        follow_size(window);
        return 0;
    case WM_MEASUREITEM:
        if (console_bar_measure_item((MEASUREITEMSTRUCT *) lparam)) {
            return TRUE;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_DRAWITEM:
        if (console_bar_draw_item((const DRAWITEMSTRUCT *) lparam)) {
            return TRUE;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_COMMAND:
        if (fonts_choose(console_bar_command(window, wparam, fonts_chosen()))) {
            view_fit(window);
        }
        return 0;
    case WM_SETFOCUS:
        render_focus(window, TRUE);
        return 0;
    case WM_KILLFOCUS:
        render_focus(window, FALSE);
        keys_release();
        return 0;
    case WM_MOUSEMOVE:
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP:
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP:
        if (keys_pointer(window, message, wparam, lparam)) {
            return 0;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_SYSCOMMAND:
        if (wparam == CONSOLE_BAR_TOOLBAR) {
            toggle_band(window);
            return 0;
        }
        /* Properties opens nothing yet (PROVISIONAL). */
        if (wparam == CONSOLE_BAR_PROPERTIES) {
            return 0;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_CLOSE:
        /* A console's window goes with its console, not at its user's word. */
        keys_close(window);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        /*
         * The kernel's call to look at the console. Any program can post
         * it, so the console itself is asked; and the window is not closed
         * from here, inside whatever loop gave the message out, but by the
         * program's own loop once that has the thread again.
         */
        if (message >= REGISTERED_FIRST && message == ended_message()) {
            gone = gone || keys_console_gone();
            return 0;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    }
}
