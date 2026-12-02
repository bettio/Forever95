/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * SetWindowPlacement with a normal rectangle wholly off the work area: at
 * CW_USEDEFAULT's coordinates, as Paint places its frame the first time, it
 * comes to the work area's top left; far to the right and below, to its
 * bottom right; its size kept either way. One on the work area stays where
 * it is put. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
    unsigned int length;
    unsigned int flags;
    unsigned int showCmd;
    POINT ptMinPosition;
    POINT ptMaxPosition;
    RECT rcNormalPosition;
} WINDOWPLACEMENT;

typedef struct
{
    unsigned int style;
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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int x, int y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance,
                                                      void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall SetWindowPlacement(void *hWnd, const WINDOWPLACEMENT *lpwndpl);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define CW_USEDEFAULT ((long) 0x80000000UL)
#define SW_SHOWNORMAL 1U
#define SPI_GETWORKAREA 48U

static void *window;

/* Whether the window is at left, top and 275 by 400, after placing it at the rectangle. */
static int placed_at(long from_left, long from_top, long left, long top)
{
    WINDOWPLACEMENT place = {sizeof(place), 0, SW_SHOWNORMAL, {0, 0}, {0, 0},
                             {from_left, from_top, from_left + 275, from_top + 400}};
    RECT seen;

    return SetWindowPlacement(window, &place) && GetWindowRect(window, &seen) &&
           seen.left == left && seen.top == top && seen.right == left + 275 &&
           seen.bottom == top + 400;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_PLACED"};
    unsigned long checks = 0;
    RECT work;

    (void) RegisterClassA(&kind);
    window = CreateWindowExA(0, "F95_PLACED", "Placed", WS_OVERLAPPEDWINDOW, 10, 10, 100, 100, 0,
                             0, GetModuleHandleA(0), 0);
    if (window == 0 || !SystemParametersInfoA(SPI_GETWORKAREA, 0, &work, 0)) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    if (placed_at(CW_USEDEFAULT, CW_USEDEFAULT, work.left, work.top)) {
        checks |= APP_GUI_PLACEMENT_DEFAULT;
    }
    if (placed_at(5000, 3000, work.right - 275, work.bottom - 400)) {
        checks |= APP_GUI_PLACEMENT_FAR;
    }
    if (placed_at(30, 20, 30, 20) && placed_at(-100, -100, -100, -100)) {
        checks |= APP_GUI_PLACEMENT_KEPT;
    }
    (void) DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
