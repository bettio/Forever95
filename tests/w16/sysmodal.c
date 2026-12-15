/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window made system-modal (ADR-294), as Windows 95's hard-error boxes
 * are: a click on another window reaches no window, one on it reaches it,
 * and a key goes to it; GetSysModalWindow names it, and its destruction ends
 * it. Two windows, A at 100,100 made system-modal and B at 300,300; the
 * script clicks in B, then in A, then types a key; a timer of B's ends the
 * run.
 */
#include "kit.h"

const char w16_name[] = "W16SYSM";

static HWND modal;
static HWND other;
static int modal_clicks;
static int other_clicks;
static int modal_keys;
static int other_keys;

LRESULT FAR PASCAL __export W16SysmWnd(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_LBUTTONDOWN) {
        if (hwnd == modal) {
            modal_clicks++;
        } else {
            other_clicks++;
        }
        return 0;
    }
    if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
        if (hwnd == modal) {
            modal_keys++;
        } else {
            other_keys++;
        }
    }
    if (msg == WM_TIMER) {
        KillTimer(hwnd, 1);
        DestroyWindow(modal);
        w16_line("clicks");
        w16_dec("modal", modal_clicks);
        w16_dec("other", other_clicks);
        w16_dec("modal_keys", modal_keys);
        w16_dec("other_keys", other_keys);
        w16_dec("none_after", GetSysModalWindow() == NULL);
        w16_flush();
        DestroyWindow(other);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    MSG msg;

    wc.style = 0;
    wc.lpfnWndProc = W16SysmWnd;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) GetStockObject(WHITE_BRUSH);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16SYSM";
    RegisterClass(&wc);
    modal = CreateWindow("W16SYSM", "A", WS_POPUP | WS_BORDER | WS_VISIBLE, 100, 100, 100, 60,
                         NULL, NULL, instance, NULL);
    other = CreateWindow("W16SYSM", "B", WS_POPUP | WS_BORDER | WS_VISIBLE, 300, 300, 100, 60,
                         NULL, NULL, instance, NULL);
    w16_line("set");
    w16_dec("none_before", SetSysModalWindow(modal) == NULL);
    w16_dec("named", GetSysModalWindow() == modal);
    w16_flush();
    SetTimer(other, 1, 3000, NULL);
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return 19;
}
