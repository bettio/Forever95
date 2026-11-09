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

static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    HDC dc = BeginPaint(window, &paint_info);
    RECT edge = {0, 0, VIEW_CLIENT_WIDTH, VIEW_CLIENT_HEIGHT};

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
        return 0;
    case WM_SYSCOMMAND:
        /* Properties opens nothing yet (PROVISIONAL). */
        if (wparam == VIEW_COMMAND_PROPERTIES) {
            return 0;
        }
        return DefWindowProcA(window, message, wparam, lparam);
    case WM_CLOSE:
        /* A console's window goes with its console, not at its user's word (PROVISIONAL: B2). */
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}
