/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A message box owned by the window a 16-bit program names, as FreeCell's
 * "quit this game?" is: while it is up, a timer of the window's finds the
 * box active, owned by the window, and the window disabled, then closes the
 * box with its OK; after it the window is enabled again.
 */
#include "kit.h"

const char w16_name[] = "W16OWN";

static int owned = -1;
static int enabled = -1;

LRESULT FAR PASCAL __export W16OwnWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_TIMER) {
        HWND box = GetActiveWindow();

        KillTimer(hwnd, 1);
        owned = box != hwnd && GetWindow(box, GW_OWNER) == hwnd;
        enabled = IsWindowEnabled(hwnd);
        /* A lone OK is numbered IDCANCEL. */
        PostMessage(box, WM_COMMAND, IDCANCEL, 0L);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;
    int answer;

    wc.style = 0;
    wc.lpfnWndProc = W16OwnWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = NULL;
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16OWN";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16OWN", "W16OWN", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 200, 100,
                        NULL, NULL, instance, NULL);
    SetTimer(hwnd, 1, 100, NULL);
    answer = MessageBox(hwnd, "Owned?", "W16OWN", MB_OK);
    w16_line("box");
    w16_dec("answer", answer);
    w16_dec("owned", owned);
    w16_dec("owner_enabled", enabled);
    w16_dec("enabled_after", IsWindowEnabled(hwnd));
    w16_flush();
    DestroyWindow(hwnd);
    return 18;
}
