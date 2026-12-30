/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window whose class has no icon is asked for one of its own when its
 * caption is first drawn, once, and has it there from then on.
 */
#include "kit.h"

const char w16_name[] = "W16DRAGI";

static BYTE and_bits[128];
static BYTE xor_bits[128];
static HICON icon;
static int asked;

LRESULT FAR PASCAL __export W16DragIProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_QUERYDRAGICON) {
        asked++;
        w16_line("asked");
        w16_dec("wparam", wp);
        w16_dec("lparam", lp);
        w16_flush();
        return MAKELONG(icon, 0);
    }

    return DefWindowProc(hwnd, msg, wp, lp);
}

static void waiting(void)
{
    MSG msg;

    while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessage(&msg);
    }
}

static void caption(const char *tag, HWND hwnd)
{
    HDC hdc = GetWindowDC(hwnd);

    w16_line(tag);
    w16_dec("asked", asked);
    w16_hex("left", GetPixel(hdc, 8, 12), 6);
    w16_hex("right", GetPixel(hdc, 17, 12), 6);
    w16_dec("past", GetPixel(hdc, 26, 12) == GetPixel(hdc, 8, 12));
    w16_flush();
    ReleaseDC(hwnd, hdc);
}

int w16_main(void)
{
    WNDCLASS wc = {0};
    HWND hwnd;
    int index;

    for (index = 0; index < 128; index++) {
        xor_bits[index] = 0xFF;
    }
    icon = CreateIcon((HINSTANCE) w16_init[5], 32, 32, 1, 1, and_bits, xor_bits);
    wc.lpfnWndProc = W16DragIProc;
    wc.hInstance = (HINSTANCE) w16_init[5];
    wc.hbrBackground = GetStockObject(GRAY_BRUSH);
    wc.lpszClassName = "W16DragI";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16DragI", "", WS_OVERLAPPEDWINDOW, 20, 20, 300, 150, NULL, NULL,
                        wc.hInstance, NULL);
    waiting();
    w16_line("created");
    w16_dec("asked", asked);
    w16_flush();
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    waiting();
    caption("shown", hwnd);
    ShowWindow(hwnd, SW_SHOWMINNOACTIVE);
    waiting();
    ShowWindow(hwnd, SW_SHOWNORMAL);
    waiting();
    caption("restored", hwnd);
    DestroyWindow(hwnd);

    /* A dialog's frame shows no icon that it was not given, so it is not asked for one. */
    hwnd = CreateWindowEx(WS_EX_DLGMODALFRAME, "W16DragI", "", WS_POPUP | WS_CAPTION | WS_SYSMENU,
                          20, 20, 300, 150, NULL, NULL, wc.hInstance, NULL);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    waiting();
    caption("framed", hwnd);
    DestroyWindow(hwnd);
    hwnd = CreateWindow("W16DragI", "", WS_POPUP | WS_CAPTION, 20, 20, 300, 150, NULL, NULL,
                        wc.hInstance, NULL);
    ShowWindow(hwnd, SW_SHOWNORMAL);
    UpdateWindow(hwnd);
    waiting();
    caption("no_menu", hwnd);
    DestroyWindow(hwnd);
    DestroyIcon(icon);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
