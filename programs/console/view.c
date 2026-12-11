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
 */

#include "view.h"

int view_edge_top(void)
{
    return toolbar_shown() ? VIEW_BAND_HEIGHT : 0;
}

static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(window, &paint_info);
    int top = view_edge_top();
    RECT edge = {0, top, VIEW_CLIENT_WIDTH, top + VIEW_TEXT_HEIGHT + 2 * VIEW_EDGE};

    toolbar_paint(window, dc, &paint_info.rcPaint);
    DrawEdge(dc, &edge, EDGE_SUNKEN, BF_RECT);
    render_text(dc, &paint_info.rcPaint);
    EndPaint(window, &paint_info);
    render_cursor(window);
}

LRESULT WINAPI view_procedure(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case WM_PAINT:
        paint(window);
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
