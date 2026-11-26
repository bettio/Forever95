/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The work area program: it keeps a taskbar's strip out of the work area with
 * SPI_SETWORKAREA, as a shell does, and maximizes a window into what is left;
 * then gives the whole screen back and maximizes again (ADR-185). It reports
 * in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    POINT ptReserved;
    POINT ptMaxSize;
    POINT ptMaxPosition;
    POINT ptMinTrackSize;
    POINT ptMaxTrackSize;
} MINMAXINFO;

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                 long lParam);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction, unsigned int uiParam,
                                                         void *pvParam, unsigned int fWinIni);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WM_GETMINMAXINFO 0x0024U
#define WM_SYSCOMMAND 0x0112U
#define SC_MAXIMIZE 0xF030U
#define SPI_SETWORKAREA 47U
#define SPI_GETWORKAREA 48U

/* The work area a 28-pixel taskbar at the bottom of the screen leaves. */
#define BAR_TOP 452L

void mainCRTStartup(void);

static MINMAXINFO proposed;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    if (message == WM_GETMINMAXINFO) {
        proposed = *(const MINMAXINFO *) lparam;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int rect_is(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

static int work_area_is(long left, long top, long right, long bottom)
{
    RECT work = {-1, -1, -1, -1};

    return SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0) &&
           rect_is(&work, left, top, right, bottom);
}

/* A new window maximized: where it went, and what WM_GETMINMAXINFO proposed. */
static int maximized_to(long left, long top, long right, long bottom)
{
    RECT placed = {0, 0, 0, 0};
    void *window = CreateWindowExA(0, "WorkArea", "WORK AREA", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                   30, 30, 200, 100, 0, 0, GetModuleHandleA(0), 0);
    int fits;

    if (window == 0) {
        return 0;
    }
    proposed.ptMaxSize.x = 0;
    SendMessageA(window, WM_SYSCOMMAND, SC_MAXIMIZE, 0);
    fits = GetWindowRect(window, &placed) && rect_is(&placed, left, top, right, bottom) &&
           proposed.ptMaxPosition.x == left && proposed.ptMaxPosition.y == top &&
           proposed.ptMaxSize.x == right - left && proposed.ptMaxSize.y == bottom - top;
    DestroyWindow(window);

    return fits;
}

void mainCRTStartup(void)
{
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "WorkArea"};
    RECT bar_left = {0, 0, 640, BAR_TOP};
    RECT past = {-10, -20, 700, 400};
    RECT empty = {10, 10, 10, 20};
    unsigned long checks = 0;

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);

    if (work_area_is(0, 0, 640, 480)) {
        checks |= APP_WORK_AREA_SCREEN;
    }
    if (SystemParametersInfoA(SPI_SETWORKAREA, 0, &bar_left, 0) &&
        work_area_is(0, 0, 640, BAR_TOP)) {
        checks |= APP_WORK_AREA_SET;
    }
    if (maximized_to(-4, -4, 644, BAR_TOP + 4)) {
        checks |= APP_WORK_AREA_MAXIMIZED;
    }
    /* An empty one is answered TRUE and changes nothing (Q95SPI wempty). */
    if (SystemParametersInfoA(SPI_SETWORKAREA, 0, &past, 0) && work_area_is(0, 0, 640, 400) &&
        SystemParametersInfoA(SPI_SETWORKAREA, 0, &empty, 0) && work_area_is(0, 0, 640, 400)) {
        checks |= APP_WORK_AREA_CUT;
    }
    if (SystemParametersInfoA(SPI_SETWORKAREA, 0, 0, 0) && work_area_is(0, 0, 640, 480) &&
        maximized_to(-4, -4, 644, 484)) {
        checks |= APP_WORK_AREA_WHOLE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
