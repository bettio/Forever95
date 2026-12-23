/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The mouse's wheel, which came after Windows 95, in a 16-bit program. Its
 * list box is the system's own and scrolls; its own window and its message
 * loop never see WM_MOUSEWHEEL, whose turn a 16-bit wParam has no room for,
 * and the window's scroll bar stays. The script turns the wheel over the list
 * box, types F, which gives the window the focus, turns it again and types Q.
 */
#include "kit.h"

const char w16_name[] = "W16WHEEL";

/* Introduced in Windows NT 4.0; not in Windows 95. */
#define WHEEL_MESSAGE 0x020A

#define ITEMS 30

static HWND list;
static int in_loop;
static int in_window;
static int scrolled;

LRESULT FAR PASCAL __export W16WheelWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WHEEL_MESSAGE) {
        in_window++;
    }
    if (msg == WM_VSCROLL) {
        scrolled++;
    }
    if (msg == WM_DESTROY) {
        PostQuitMessage(0);
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    char text[] = "item 00";
    HWND window;
    WNDCLASS wc;
    MSG msg;
    int item;

    wc.style = 0;
    wc.lpfnWndProc = W16WheelWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16WHEEL";
    RegisterClass(&wc);
    window = CreateWindow("W16WHEEL", "wheel", WS_POPUP | WS_BORDER | WS_VISIBLE | WS_VSCROLL, 100,
                          100, 200, 150, NULL, NULL, instance, NULL);
    list = CreateWindow("LISTBOX", "", WS_CHILD | WS_VISIBLE | WS_VSCROLL, 10, 10, 120, 100, window,
                        (HMENU) 1, instance, NULL);
    for (item = 0; item < ITEMS; item++) {
        text[5] = (char) ('0' + item / 10);
        text[6] = (char) ('0' + item % 10);
        SendMessage(list, LB_ADDSTRING, 0, (LPARAM) (LPCSTR) text);
    }
    SetScrollRange(window, SB_VERT, 0, 100, FALSE);
    SetFocus(list);
    while (GetMessage(&msg, NULL, 0, 0)) {
        if (msg.message == WHEEL_MESSAGE) {
            in_loop++;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == 'F') {
            w16_line("list");
            w16_dec("top", (int) SendMessage(list, LB_GETTOPINDEX, 0, 0));
            w16_flush();
            SetFocus(window);
            continue;
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == 'Q') {
            w16_line("window");
            w16_dec("in_loop", in_loop);
            w16_dec("in_window", in_window);
            w16_dec("scrolled", scrolled);
            w16_dec("position", GetScrollPos(window, SB_VERT));
            w16_flush();
            DestroyWindow(window);
            continue;
        }
        DispatchMessage(&msg);
    }
    return 23;
}
