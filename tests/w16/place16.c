/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * USER's GetWindowPlacement for a 16-bit program (ADR-511): a top-level
 * window's normal, maximized, minimized and restored states (to maximized,
 * then to normal) in a
 * WINDOWPLACEMENT of 16-bit words, a child's, a destroyed window's, and a
 * structure whose length is not its 22 bytes refused with nothing written.
 * Each call's structure sits in 24 bytes of 0CCh, its length set first, so
 * the line says which bytes past it changed.
 */
#include "kit.h"

#define PLACE_BYTES 24

const char w16_name[] = "W16PLACE";

LRESULT FAR PASCAL __export W16PlaceProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void place(const char *tag, HWND hwnd, UINT length)
{
    static BYTE bytes[PLACE_BYTES];
    WINDOWPLACEMENT FAR *wp = (WINDOWPLACEMENT FAR *) bytes;
    WORD at;
    WORD changed = 0;
    BOOL ok;

    for (at = 0; at < PLACE_BYTES; at++) {
        bytes[at] = 0xCC;
    }
    wp->length = length;
    ok = GetWindowPlacement(hwnd, wp);
    for (at = 2; at < PLACE_BYTES; at++) {
        if (bytes[at] != 0xCC) {
            changed++;
        }
    }
    w16_line("place");
    w16_text("n", tag);
    w16_dec("ok", ok);
    w16_dec("length", wp->length);
    w16_dec("changed", changed);
    w16_dec("tail", bytes[22] == 0xCC && bytes[23] == 0xCC);
    if (ok) {
        w16_dec("flags", wp->flags);
        w16_dec("show", wp->showCmd);
        w16_flush();
        w16_line("where");
        w16_text("n", tag);
        w16_dec("min_x", wp->ptMinPosition.x);
        w16_dec("min_y", wp->ptMinPosition.y);
        w16_dec("max_x", wp->ptMaxPosition.x);
        w16_dec("max_y", wp->ptMaxPosition.y);
        w16_dec("left", wp->rcNormalPosition.left);
        w16_dec("top", wp->rcNormalPosition.top);
        w16_dec("right", wp->rcNormalPosition.right);
        w16_dec("bottom", wp->rcNormalPosition.bottom);
    }
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;
    HWND child;
    HWND gone;

    wc.style = 0;
    wc.lpfnWndProc = W16PlaceProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16PLACE";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16PLACE", "Placement", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 30, 200, 100,
                        NULL, NULL, instance, NULL);
    child = CreateWindow("W16PLACE", "Child", WS_CHILD | WS_VISIBLE, 10, 5, 50, 20, hwnd,
                         (HMENU) 7, instance, NULL);

    place("normal", hwnd, sizeof(WINDOWPLACEMENT));
    place("length0", hwnd, 0);
    place("length44", hwnd, 44);
    ShowWindow(hwnd, SW_SHOWMAXIMIZED);
    place("maximized", hwnd, sizeof(WINDOWPLACEMENT));
    ShowWindow(hwnd, SW_MINIMIZE);
    place("minimized", hwnd, sizeof(WINDOWPLACEMENT));
    ShowWindow(hwnd, SW_RESTORE);
    place("restored", hwnd, sizeof(WINDOWPLACEMENT));
    ShowWindow(hwnd, SW_RESTORE);
    place("restored_again", hwnd, sizeof(WINDOWPLACEMENT));
    place("child", child, sizeof(WINDOWPLACEMENT));

    gone = CreateWindow("W16PLACE", "Gone", WS_POPUP, 0, 0, 10, 10, NULL, NULL, instance, NULL);
    DestroyWindow(gone);
    place("destroyed", gone, sizeof(WINDOWPLACEMENT));
    DestroyWindow(hwnd);
    return 41;
}
