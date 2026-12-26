/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * gui.system_colors: SetSysColors as Windows 95 has it (Q124USR). Two
 * top-level windows hear of a change inside the call, a child does not; then
 * every one of them is painted, frame, ground and all, by its own messages,
 * even when nothing changed. The desktop takes its colour at once.
 */

#include <stddef.h>

#include "app_checks.h"
#include "win32.h"

#define COLOR_BACKGROUND 1
#define WS_BORDER 0x00800000UL
#define WM_NCPAINT 0x0085
#define WM_ERASEBKGND 0x0014
#define WM_SYSCOLORCHANGE 0x0015
#define ERROR_NOACCESS 998
#define MARKER 0x51245124UL
#define LOGGED 64

typedef struct
{
    HWND hwnd;
    UINT message;
} Told;

static Told told[LOGGED];
static int told_count;
static HWND lower;
static HWND upper;
static HWND child;

static LRESULT WINAPI procedure(HWND hwnd, UINT message, WPARAM wParam, LPARAM lParam)
{
    if ((message == WM_SYSCOLORCHANGE || message == WM_PAINT || message == WM_NCPAINT ||
         message == WM_ERASEBKGND) &&
        told_count < LOGGED) {
        told[told_count].hwnd = hwnd;
        told[told_count].message = message;
        told_count++;
    }
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void pump(void)
{
    MSG message;

    while (PeekMessageA(&message, NULL, 0, 0, PM_REMOVE)) {
        DispatchMessageA(&message);
    }
}

static BOOL set(int count, const int *indexes, const DWORD *values)
{
    unsigned long before;
    unsigned long after;
    BOOL answer;

    pump();
    told_count = 0;
    SetLastError(MARKER);
    __asm__ volatile("movl %%esp, %0" : "=r"(before));
    answer = SetSysColors(count, indexes, values);
    __asm__ volatile("movl %%esp, %0" : "=r"(after));
    return before == after ? answer : -1;
}

/* Inside the call the two top-level windows alone, from the top, and nothing else yet. */
static int heard(void)
{
    return told_count == 2 && told[0].hwnd == upper && told[1].hwnd == lower &&
           told[0].message == WM_SYSCOLORCHANGE && told[1].message == WM_SYSCOLORCHANGE &&
           GetLastError() == MARKER;
}

/* Afterwards each window's paint, with its frame and its ground, once each. */
static int painted(void)
{
    static const UINT wanted[] = {WM_PAINT, WM_NCPAINT, WM_ERASEBKGND};
    const HWND windows[] = {lower, upper, child};

    told_count = 0;
    pump();
    for (int window = 0; window < 3; window++) {
        for (int kind = 0; kind < 3; kind++) {
            int count = 0;

            for (int at = 0; at < told_count; at++) {
                count += told[at].hwnd == windows[window] && told[at].message == wanted[kind];
            }
            if (count != 1) {
                return 0;
            }
        }
    }
    return 1;
}

static DWORD pixel_of(HWND window, int x, int y)
{
    HDC dc = GetDC(window);
    DWORD color = GetPixel(dc, x, y);

    ReleaseDC(window, dc);
    return color;
}

static HWND window_at(DWORD style, int x, int y, HWND parent)
{
    return CreateWindowExA(0, "SystemColors", "", style | WS_VISIBLE, x, y, 120, 90, parent, NULL,
                           GetModuleHandleA(NULL), NULL);
}

void mainCRTStartup(void)
{
    static const int two[] = {COLOR_3DFACE, COLOR_BACKGROUND};
    static const DWORD colors[] = {0x00112233, 0x00445566};
    static const DWORD first[] = {0x00C0C0C0, 0x00808000};
    static const int outside[] = {25, -1, 0x7FFFFFFF};
    static const DWORD nothing[] = {1, 2, 3};
    static WNDCLASSA wc;
    unsigned long checks = 0;
    int balanced = 1;
    HBRUSH brush = GetSysColorBrush(COLOR_3DFACE);
    BOOL answer;

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(NULL);
    wc.hbrBackground = (HBRUSH) (COLOR_3DFACE + 1);
    wc.lpszClassName = "SystemColors";
    RegisterClassA(&wc);
    lower = window_at(WS_POPUP | WS_BORDER | WS_CLIPCHILDREN, 20, 20, NULL);
    child = window_at(WS_CHILD | WS_BORDER, 60, 40, lower);
    upper = window_at(WS_POPUP | WS_BORDER, 300, 20, NULL);

    answer = set(2, two, colors);
    balanced &= answer != -1;
    if (answer == TRUE && GetSysColor(COLOR_3DFACE) == colors[0] &&
        GetSysColor(COLOR_BACKGROUND) == colors[1] && GetSysColor(COLOR_WINDOW) == 0x00FFFFFF &&
        GetSysColorBrush(COLOR_3DFACE) == brush) {
        checks |= APP_SYSTEM_COLORS_SET;
    }
    if (heard()) {
        checks |= APP_SYSTEM_COLORS_TOLD;
    }
    if (pixel_of(NULL, 600, 400) == colors[1] && pixel_of(lower, 5, 5) == first[0] && painted() &&
        pixel_of(lower, 5, 5) == colors[0] && pixel_of(child, 5, 5) == colors[0] &&
        pixel_of(upper, 5, 5) == colors[0]) {
        checks |= APP_SYSTEM_COLORS_DRAWN;
    }

    answer = set(2, two, colors);
    if (answer == TRUE && heard() && painted() && set(0, NULL, NULL) == TRUE && heard() &&
        painted()) {
        checks |= APP_SYSTEM_COLORS_SAME;
    }
    answer = set(3, outside, nothing);
    if (answer == TRUE && heard() && painted() && GetSysColor(24) == 0x00E1FFFF &&
        GetSysColor(0) == 0x00C0C0C0 && GetSysColor(25) == 0) {
        checks |= APP_SYSTEM_COLORS_PAST;
    }
    answer = set(2, two, (const DWORD *) 0x10);
    if (answer == FALSE && GetLastError() == ERROR_NOACCESS && told_count == 0 &&
        GetSysColor(COLOR_3DFACE) == colors[0]) {
        checks |= APP_SYSTEM_COLORS_UNREAD;
    }
    answer = set(2, two, first);
    if (answer == TRUE && painted() && pixel_of(NULL, 600, 400) == first[1] &&
        pixel_of(upper, 5, 5) == first[0]) {
        checks |= APP_SYSTEM_COLORS_KEPT;
    }
    DestroyWindow(upper);
    DestroyWindow(lower);
    if (balanced) {
        checks |= APP_SYSTEM_COLORS_STACK_BALANCE;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
