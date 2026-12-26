/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Hundreds of DCs at once, as a program has that keeps one for each of its
 * controls: memory DCs, a window's, and the states SaveDC keeps. Each has a
 * state of its own, draws, and is gone once it is deleted. It deletes half
 * and leaves the rest, which the end of the program takes back. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define BLACKNESS 0x00000042UL
#define WHITENESS 0x00FF0062UL
#define BLACK 0x00000000UL
#define WHITE 0x00FFFFFFUL

#define MEMORY_DCS 300
#define WINDOW_DCS 100
#define LEVELS 100
#define LEVEL_BACK 40
#define SIDE 8

static void *memory_dcs[MEMORY_DCS];
static void *window_dcs[WINDOW_DCS];

static unsigned long color_of(int index)
{
    return (unsigned long) index + 1;
}

/* Black, then white: what is read back is what was drawn. */
static int draws(void *dc)
{
    int black = PatBlt(dc, 0, 0, SIDE, SIDE, BLACKNESS) != 0 && GetPixel(dc, 3, 3) == BLACK;

    return black && PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS) != 0 && GetPixel(dc, 3, 3) == WHITE;
}

static int make_memory_dcs(void)
{
    int good = 1;
    int index;

    for (index = 0; index < MEMORY_DCS; index++) {
        memory_dcs[index] = CreateCompatibleDC(0);
        good = good && memory_dcs[index] != 0;
        (void) SetTextColor(memory_dcs[index], color_of(index));
    }
    for (index = 0; index < MEMORY_DCS; index++) {
        good = good && GetTextColor(memory_dcs[index]) == color_of(index);
    }

    return good;
}

static int make_window_dcs(void *window)
{
    int good = 1;
    int index;

    for (index = 0; index < WINDOW_DCS; index++) {
        window_dcs[index] = GetDC(window);
        good = good && window_dcs[index] != 0;
    }

    return good && draws(window_dcs[WINDOW_DCS - 1]);
}

/* A bitmap goes into one memory DC at a time, wherever that DC is. */
static int select_in_last(void)
{
    void *last = memory_dcs[MEMORY_DCS - 1];
    void *bitmap = CreateCompatibleBitmap(window_dcs[0], SIDE, SIDE);
    void *before = SelectObject(last, bitmap);

    return before != 0 && draws(last) && SelectObject(memory_dcs[0], bitmap) == 0 &&
           SelectObject(last, before) == bitmap && SelectObject(memory_dcs[0], bitmap) == before;
}

/* Level by level, back to one in the middle, and to the one under it. */
static int save_levels(void *dc)
{
    unsigned long color = GetTextColor(dc);
    int good = 1;
    int level;

    for (level = 1; level <= LEVELS; level++) {
        (void) SetTextColor(dc, color_of(level));
        good = good && SaveDC(dc) == level;
    }
    good = good && RestoreDC(dc, LEVEL_BACK) != 0 && GetTextColor(dc) == color_of(LEVEL_BACK);
    good = good && RestoreDC(dc, LEVEL_BACK) == 0;
    good = good && RestoreDC(dc, -1) != 0 && GetTextColor(dc) == color_of(LEVEL_BACK - 1);
    (void) SetTextColor(dc, color);

    return good && SaveDC(dc) == LEVEL_BACK - 1;
}

static int delete_half(void)
{
    int good = 1;
    int index;

    for (index = 0; index < MEMORY_DCS; index += 2) {
        good = good && DeleteDC(memory_dcs[index]) != 0;
    }
    for (index = 0; index < MEMORY_DCS; index += 2) {
        good = good && DeleteDC(memory_dcs[index]) == 0;
        good = good && GetTextColor(memory_dcs[index + 1]) == color_of(index + 1);
    }
    /* And as many again, in the room they leave. */
    for (index = 0; index < MEMORY_DCS; index += 2) {
        memory_dcs[index] = CreateCompatibleDC(0);
        good = good && memory_dcs[index] != 0 && GetTextColor(memory_dcs[index]) == BLACK;
    }

    return good;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    void *window;

    window_class.lpfnWndProc = (void *) DefWindowProcA;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "F95_MANY_DCS";
    (void) RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_MANY_DCS", "many", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 20, 20,
                             200, 120, 0, 0, GetModuleHandleA(0), 0);
    if (window == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    if (make_memory_dcs()) {
        checks |= APP_GUI_MANY_DCS_MEMORY;
    }
    if (make_window_dcs(window)) {
        checks |= APP_GUI_MANY_DCS_WINDOW;
    }
    if (select_in_last()) {
        checks |= APP_GUI_MANY_DCS_SELECT;
    }
    if (save_levels(memory_dcs[MEMORY_DCS - 1])) {
        checks |= APP_GUI_MANY_DCS_LEVELS;
    }
    if (delete_half()) {
        checks |= APP_GUI_MANY_DCS_DELETED;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
