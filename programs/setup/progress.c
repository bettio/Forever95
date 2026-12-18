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
 * The copying page's progress bar: a sunken frame filled with blocks of the
 * selection's colour from the left, as Windows 95's progress bars were. A
 * class of this program's own: COMCTL32's would make Setup need Windows'
 * own DLL before it has taken any (ADR-455).
 */

#include "f95setup.h"

#define BLOCK_WIDTH 8
#define BLOCK_GAP 2
#define INSET 2
/* The window's extra words: the steps done, and all of them. */
#define WORD_DONE 0
#define WORD_TOTAL 4
#define EXTRA_BYTES 8

static void paint(HWND window)
{
    PAINTSTRUCT paint_info;
    RECT client;
    HDC dc = BeginPaint(window, &paint_info);
    LONG done = GetWindowLongA(window, WORD_DONE);
    LONG total = GetWindowLongA(window, WORD_TOTAL);

    GetClientRect(window, &client);
    FillRect(dc, &client, GetSysColorBrush(COLOR_BTNFACE));
    DrawEdge(dc, &client, BDR_SUNKENOUTER, BF_RECT);
    if (total > 0) {
        LONG inner = client.right - client.left - 2 * INSET;
        LONG filled = inner * (done > total ? total : done) / total;
        HBRUSH brush = GetSysColorBrush(COLOR_HIGHLIGHT);

        for (LONG x = 0; x < filled; x += BLOCK_WIDTH + BLOCK_GAP) {
            RECT block = {client.left + INSET + x, client.top + INSET,
                          client.left + INSET + x + BLOCK_WIDTH, client.bottom - INSET};

            if (block.right > client.left + INSET + filled) {
                block.right = client.left + INSET + filled;
            }
            FillRect(dc, &block, brush);
        }
    }
    EndPaint(window, &paint_info);
}

static LRESULT WINAPI progress_proc(HWND window, UINT message, WPARAM wparam, LPARAM lparam)
{
    switch (message) {
    case SETUP_PROGRESS_SET:
        SetWindowLongA(window, WORD_DONE, (LONG) wparam);
        SetWindowLongA(window, WORD_TOTAL, (LONG) lparam);
        InvalidateRect(window, 0, FALSE);
        return 0;
    case WM_PAINT:
        paint(window);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    default:
        return DefWindowProcA(window, message, wparam, lparam);
    }
}

BOOL setup_progress_register(HINSTANCE instance)
{
    WNDCLASSA progress_class = {0};

    progress_class.lpfnWndProc = progress_proc;
    progress_class.cbWndExtra = EXTRA_BYTES;
    progress_class.hInstance = instance;
    progress_class.hCursor = LoadCursorA(0, IDC_ARROW);
    progress_class.lpszClassName = SETUP_PROGRESS_CLASS;

    return RegisterClassA(&progress_class) != 0;
}
