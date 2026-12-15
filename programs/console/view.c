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
 * The window is the size of its text, 80 by 25 cells of the font list's
 * choosing, with its edge, its toolbar and its frame (D2: for a text W by H
 * the window is W + 12 by H + 59, or H + 31 without the toolbar). It can be
 * made smaller, and then shows its text's top left; never larger, a
 * maximized one staying its own size.
 */

#include "view.h"

#define SM_CXVSCROLL 2
#define SM_CYHSCROLL 3

int view_edge_top(void)
{
    return toolbar_shown() ? VIEW_BAND_HEIGHT : 0;
}

int view_text_width(void)
{
    return VIEW_COLUMNS * fonts_face()->width;
}

int view_text_height(void)
{
    return VIEW_ROWS * fonts_face()->height;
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

/*
 * A text larger than the largest window is cut. Windows 95 gives the window
 * scroll bars then, and a bar takes its room from the other direction: a
 * window cut in width is taller by a bar where it has the room (D2: 12 x 16's
 * is 464 high, where its text and frame make 459). The window is sized so
 * here; its bars are not drawn yet, and the text's right and bottom do not
 * show. A window cut in height alone is unmeasured (PROVISIONAL).
 */
SIZE view_window_size(void)
{
    RECT frame = {0, 0, view_text_width() + 2 * VIEW_EDGE,
                  view_edge_top() + view_text_height() + 2 * VIEW_EDGE};
    RECT limits;
    SIZE size;

    AdjustWindowRectEx(&frame, WS_OVERLAPPEDWINDOW, FALSE, 0);
    size.cx = frame.right - frame.left;
    size.cy = frame.bottom - frame.top;
    if (reach(&limits)) {
        LONG widest = limits.right - limits.left;
        LONG tallest = limits.bottom - limits.top;
        LONG bar_width = GetSystemMetrics(SM_CXVSCROLL);
        LONG bar_height = GetSystemMetrics(SM_CYHSCROLL);
        BOOL across = size.cx > widest;
        BOOL down = size.cy + (across ? bar_height : 0) > tallest;

        if (down && !across) {
            across = size.cx + bar_width > widest;
        }
        if (across) {
            size.cy += bar_height;
        }
        if (down) {
            size.cx += bar_width;
        }
        if (size.cx > widest) {
            size.cx = widest;
        }
        if (size.cy > tallest) {
            size.cy = tallest;
        }
    }

    return size;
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
 * The edge frames what the window shows of its text, and is drawn after it:
 * in a window smaller than its text it covers the text's last pixels there.
 */
static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(window, &paint_info);
    int top = view_edge_top();
    RECT edge;

    GetClientRect(window, &edge);
    edge.top = top;
    if (edge.right > view_text_width() + 2 * VIEW_EDGE) {
        edge.right = view_text_width() + 2 * VIEW_EDGE;
    }
    if (edge.bottom > top + view_text_height() + 2 * VIEW_EDGE) {
        edge.bottom = top + view_text_height() + 2 * VIEW_EDGE;
    }
    toolbar_paint(window, dc, &paint_info.rcPaint);
    render_text(dc, &paint_info.rcPaint);
    DrawEdge(dc, &edge, EDGE_SUNKEN, BF_RECT);
    EndPaint(window, &paint_info);
    render_cursor(window);
}

/* A window is at most the size of its text, maximized too (D2: 6 x 12's 492 by 359 at -4,-4). */
static void limit_size(MINMAXINFO *limits)
{
    SIZE size = view_window_size();

    limits->ptMaxSize.x = size.cx;
    limits->ptMaxSize.y = size.cy;
    limits->ptMaxTrackSize = limits->ptMaxSize;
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
        return 0;
    case WM_MEASUREITEM:
        if (toolbar_measure_item((MEASUREITEMSTRUCT *) lparam)) {
            return TRUE;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_DRAWITEM:
        if (toolbar_draw_item((const DRAWITEMSTRUCT *) lparam)) {
            return TRUE;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_COMMAND:
        if (toolbar_command(window, wparam)) {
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
        if (wparam == VIEW_COMMAND_TOOLBAR) {
            toolbar_toggle(window);
            return 0;
        }
        /* Properties opens nothing yet (PROVISIONAL). */
        if (wparam == VIEW_COMMAND_PROPERTIES) {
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
        return DefWindowProcA(window, message, wparam, lparam);
    }
}
