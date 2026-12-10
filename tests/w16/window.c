/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit window's creation, as W1's Q101MS16 made one on Windows 95: a
 * class of the program's, a captioned window of 300x200 at (20,20), shown
 * as it is made, with 11223344h as its creation parameter. Its procedure
 * keeps each message's number in order, and what CREATESTRUCT, MINMAXINFO,
 * WINDOWPOS and NCCALCSIZE held. Then its loop: a message sent to itself,
 * the one Acrobat's installer posts itself (WM_USER+28h with FA3387CDh),
 * and WM_CLOSE, whose window ends the loop with PostQuitMessage's 7.
 */
#include "kit.h"

const char w16_name[] = "W16WIN";

#define SEEN 48

static WORD seen[SEEN];
static int seen_count;
static CREATESTRUCT created;
static char created_name[16];
static char created_class[16];
static MINMAXINFO minmax;
static RECT calcsize;
static WINDOWPOS first_pos;
static int pos_count;
static DWORD posted_lparam;
static BOOL sent_in_send = 2;
static BOOL destroyed;

LRESULT FAR PASCAL __export W16WinProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (seen_count < SEEN) {
        seen[seen_count++] = msg;
    }
    switch (msg) {
    case WM_NCCREATE:
        created = *(CREATESTRUCT FAR *) lp;
        lstrcpy(created_name, created.lpszName);
        lstrcpy(created_class, created.lpszClass);
        break;
    case WM_GETMINMAXINFO:
        minmax = *(MINMAXINFO FAR *) lp;
        break;
    case WM_NCCALCSIZE:
        if (wp == 0) {
            calcsize = *(RECT FAR *) lp;
        }
        break;
    case WM_WINDOWPOSCHANGING:
        if (pos_count++ == 0) {
            first_pos = *(WINDOWPOS FAR *) lp;
        }
        break;
    case WM_USER + 1:
        sent_in_send = InSendMessage();
        return wp == 0xABCD && lp == 0x11223344L ? 0x7777BBBBL : 0;
    case WM_USER + 0x28:
        posted_lparam = lp;
        PostMessage(hwnd, WM_CLOSE, 0, 0L);
        return 0;
    case WM_DESTROY:
        destroyed = TRUE;
        PostQuitMessage(7);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void print_point(const char *x_key, const char *y_key, POINT point)
{
    w16_dec(x_key, point.x);
    w16_dec(y_key, point.y);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    ATOM atom;
    HWND hwnd;
    int at;

    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = W16WinProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16WIN";
    atom = RegisterClass(&wc);
    hwnd = CreateWindow("W16WIN", "W16 window", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20, 300, 200,
                        NULL, NULL, instance, (LPVOID) 0x11223344L);

    w16_line("made");
    w16_dec("atom", atom != 0);
    w16_dec("window", hwnd != NULL);
    w16_dec("is_window", IsWindow(hwnd));
    w16_flush();
    for (at = 0; at < seen_count; at++) {
        w16_line("seq");
        w16_hex("msg", seen[at], 4);
        w16_flush();
    }
    w16_line("nccreate");
    w16_hex("params", (DWORD) created.lpCreateParams, 8);
    w16_dec("hinst_is_task", created.hInstance == instance);
    w16_hex("hmenu", (WORD) created.hMenu, 4);
    w16_hex("parent", (WORD) created.hwndParent, 4);
    w16_dec("cy", created.cy);
    w16_dec("cx", created.cx);
    w16_dec("y", created.y);
    w16_dec("x", created.x);
    w16_flush();
    w16_line("nccreate_names");
    w16_hex("style", created.style, 8);
    w16_text("name", created_name);
    w16_text("class", created_class);
    w16_hex("ex", created.dwExStyle, 8);
    w16_flush();
    w16_line("minmax");
    print_point("res_x", "res_y", minmax.ptReserved);
    print_point("max_x", "max_y", minmax.ptMaxSize);
    print_point("maxpos_x", "maxpos_y", minmax.ptMaxPosition);
    w16_flush();
    w16_line("minmax_track");
    print_point("mintrack_x", "mintrack_y", minmax.ptMinTrackSize);
    print_point("maxtrack_x", "maxtrack_y", minmax.ptMaxTrackSize);
    w16_flush();
    w16_line("nccalcsize");
    w16_dec("left", calcsize.left);
    w16_dec("top", calcsize.top);
    w16_dec("right", calcsize.right);
    w16_dec("bottom", calcsize.bottom);
    w16_flush();
    w16_line("windowpos");
    w16_dec("is_window", first_pos.hwnd == hwnd);
    w16_hex("flags", first_pos.flags, 4);
    w16_flush();
    w16_line("shown");
    w16_dec("was_visible", ShowWindow(hwnd, SW_HIDE) != 0);
    w16_dec("again", ShowWindow(hwnd, SW_SHOWNORMAL) != 0);
    UpdateWindow(hwnd);
    w16_flush();
    w16_line("sent");
    w16_hex("answer", SendMessage(hwnd, WM_USER + 1, 0xABCD, 0x11223344L), 8);
    w16_dec("in_send", sent_in_send);
    w16_flush();
    PostMessage(hwnd, WM_USER + 0x28, 0, 0xFA3387CDL);
    {
        MSG msg;
        int got;

        while ((got = GetMessage(&msg, NULL, 0, 0)) > 0) {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
        w16_line("loop");
        w16_hex("posted", posted_lparam, 8);
        w16_dec("destroyed", destroyed);
        w16_dec("gone", !IsWindow(hwnd));
        w16_dec("got", got);
        w16_dec("quit_code", msg.wParam);
        w16_hex("quit", msg.message, 4);
        w16_flush();
    }
    return 16;
}
