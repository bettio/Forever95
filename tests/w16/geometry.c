/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit window's place and state through USER's calls: its rectangles
 * and points, moved and placed, hidden, disabled, its text, a child of it
 * found by GetWindow and GetParent, FindWindow, focus; and USER's
 * rectangle arithmetic, in RECT16s.
 */
#include "kit.h"

const char w16_name[] = "W16GEO";

LRESULT FAR PASCAL __export W16GeoProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    return DefWindowProc(hwnd, msg, wp, lp);
}

static void print_rect(const char *tag, const RECT *rect)
{
    w16_line(tag);
    w16_dec("left", rect->left);
    w16_dec("top", rect->top);
    w16_dec("right", rect->right);
    w16_dec("bottom", rect->bottom);
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    static char text[32];
    WNDCLASS wc;
    HWND hwnd;
    HWND child;
    RECT rect;
    RECT other;
    RECT result;
    POINT point;

    wc.style = 0;
    wc.lpfnWndProc = W16GeoProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16GEO";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16GEO", "Geometry", WS_POPUP | WS_VISIBLE, 40, 30, 200, 100, NULL, NULL,
                        instance, NULL);
    child = CreateWindow("W16GEO", "Child", WS_CHILD | WS_VISIBLE, 10, 5, 50, 20, hwnd,
                         (HMENU) 7, instance, NULL);

    GetWindowRect(hwnd, &rect);
    print_rect("window", &rect);
    GetClientRect(child, &rect);
    print_rect("child_client", &rect);
    point.x = 3;
    point.y = 4;
    ClientToScreen(child, &point);
    w16_line("to_screen");
    w16_dec("x", point.x);
    w16_dec("y", point.y);
    ScreenToClient(hwnd, &point);
    w16_dec("back_x", point.x);
    w16_dec("back_y", point.y);
    w16_flush();

    MoveWindow(hwnd, 60, 50, 220, 120, TRUE);
    GetWindowRect(hwnd, &rect);
    print_rect("moved", &rect);
    SetWindowPos(hwnd, NULL, 0, 0, 180, 90, SWP_NOMOVE | SWP_NOZORDER);
    GetWindowRect(hwnd, &rect);
    print_rect("sized", &rect);

    w16_line("state");
    w16_dec("visible", IsWindowVisible(hwnd));
    w16_dec("enabled", IsWindowEnabled(hwnd));
    EnableWindow(hwnd, FALSE);
    w16_dec("disabled", !IsWindowEnabled(hwnd));
    EnableWindow(hwnd, TRUE);
    ShowWindow(hwnd, SW_HIDE);
    w16_dec("hidden", !IsWindowVisible(hwnd));
    ShowWindow(hwnd, SW_SHOWNORMAL);
    w16_dec("iconic", IsIconic(hwnd));
    w16_flush();

    SetWindowText(hwnd, "Renamed");
    w16_line("text");
    w16_dec("length", GetWindowTextLength(hwnd));
    w16_dec("got", GetWindowText(hwnd, text, sizeof(text)));
    w16_text("text", text);
    w16_flush();

    w16_line("family");
    w16_dec("child_first", GetWindow(hwnd, GW_CHILD) == child);
    w16_dec("parent", GetParent(child) == hwnd);
    w16_dec("is_child", IsChild(hwnd, child));
    w16_dec("id", GetDlgCtrlID(child));
    w16_dec("found", FindWindow("W16GEO", "Renamed") == hwnd);
    w16_dec("desktop", GetDesktopWindow() != NULL);
    SetFocus(child);
    w16_dec("focus", GetFocus() == child);
    w16_flush();

    SetRect(&rect, 10, 10, 50, 40);
    SetRect(&other, 30, 20, 80, 60);
    w16_line("rects");
    w16_dec("intersect", IntersectRect(&result, &rect, &other));
    w16_dec("i_left", result.left);
    w16_dec("i_bottom", result.bottom);
    w16_dec("union", UnionRect(&result, &rect, &other));
    w16_dec("u_right", result.right);
    point.x = 20;
    point.y = 30;
    w16_dec("in", PtInRect(&rect, point));
    InflateRect(&rect, 2, 3);
    w16_dec("inflated_top", rect.top);
    OffsetRect(&rect, -8, 0);
    w16_dec("offset_left", rect.left);
    CopyRect(&result, &rect);
    w16_dec("equal", EqualRect(&result, &rect));
    SetRectEmpty(&result);
    w16_dec("empty", IsRectEmpty(&result));
    w16_flush();

    SetWindowPos(hwnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    w16_line("topmost");
    w16_dec("set", (GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0);
    SetWindowPos(hwnd, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    w16_dec("cleared", (GetWindowLong(hwnd, GWL_EXSTYLE) & WS_EX_TOPMOST) == 0);
    w16_flush();

    DestroyWindow(hwnd);
    return 16;
}
