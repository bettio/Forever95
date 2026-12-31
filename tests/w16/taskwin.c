/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program of the shape Visual Basic gave its own: a main window that is
 * shown and has no size, and a form that it owns. Closing the form ends it.
 */
#include "kit.h"

const char w16_name[] = "W16TASKW";

static HWND form;

LRESULT FAR PASCAL __export W16TaskProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_DESTROY && hwnd == form) {
        PostQuitMessage(0);
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HWND main_window;
    MSG msg;

    wc.lpfnWndProc = W16TaskProc;
    wc.hInstance = instance;
    wc.hbrBackground = GetStockObject(LTGRAY_BRUSH);
    wc.lpszClassName = "W16TaskWin";
    if (!RegisterClass(&wc)) {
        return 1;
    }
    main_window = CreateWindow("W16TaskWin", "main", WS_POPUP | WS_SYSMENU | WS_VISIBLE, 0, 0, 0, 0,
                               NULL, NULL, instance, NULL);
    form = CreateWindow("W16TaskWin", "form", WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 40,
                        40, 200, 120, main_window, NULL, instance, NULL);
    while (GetMessage(&msg, NULL, 0, 0)) {
        DispatchMessage(&msg);
    }
    DestroyWindow(main_window);

    return 0;
}
