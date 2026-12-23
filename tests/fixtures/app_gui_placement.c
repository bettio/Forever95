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
 * it is put. A window made minimized and shown normal stands where it was
 * made, as WinMine makes its frame. It reports through its exit status
 * (ADR-029).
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall IsIconic(void *hWnd);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);
__declspec(dllimport) int __stdcall SystemParametersInfoA(unsigned int uiAction,
                                                          unsigned int uiParam, void *pvParam,
                                                          unsigned int fWinIni);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_MINIMIZE 0x20000000UL
#define CW_USEDEFAULT ((long) 0x80000000UL)
#define SW_SHOWNORMAL 1U
#define SW_SHOWMINIMIZED 2U
#define SW_SHOWMAXIMIZED 3U
#define SW_MINIMIZE 6U
#define SW_RESTORE 9U
#define WPF_RESTORETOMAXIMIZED 0x0002U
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

/* Whether a window made minimized at 40,30, 200 by 150, then shown normal, stands there. */
static int made_minimized_restored(void)
{
    void *made = CreateWindowExA(0, "F95_PLACED", "Made minimized",
                                 WS_OVERLAPPEDWINDOW | WS_MINIMIZE, 40, 30, 200, 150, 0, 0,
                                 GetModuleHandleA(0), 0);
    RECT seen = {0, 0, 0, 0};
    int iconic = 1;

    if (made == 0) {
        return 0;
    }
    (void) ShowWindow(made, SW_SHOWNORMAL);
    iconic = IsIconic(made);
    (void) GetWindowRect(made, &seen);
    (void) DestroyWindow(made);

    return !iconic && seen.left == 40 && seen.top == 30 && seen.right == 240 && seen.bottom == 180;
}

/* The window as an icon that was maximized, or that was at its normal size. */
static void as_icon(int was_maximized)
{
    (void) ShowWindow(window, was_maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL);
    (void) ShowWindow(window, SW_MINIMIZE);
}

static int normal_at(long left, long top)
{
    RECT seen;

    return !IsIconic(window) && !IsZoomed(window) && GetWindowRect(window, &seen) &&
           seen.left == left && seen.top == top && seen.right == left + 275 &&
           seen.bottom == top + 400;
}

/* An icon placed at 50,30 with a command and flags. */
static int icon_placed(unsigned int command, unsigned int flags)
{
    WINDOWPLACEMENT place = {
        sizeof(place), flags, command, {-1, -1}, {-1, -1}, {50, 30, 50 + 275, 30 + 400}};

    return SetWindowPlacement(window, &place);
}

/*
 * How an icon opens is for what opens it to say: SW_RESTORE makes it as large
 * as it was, SW_SHOWNORMAL normal, and a placement what its command or its
 * flag says, whatever it was before.
 */
static int icon_opens_as_asked(void)
{
    if (!placed_at(30, 20, 30, 20)) {
        return 0;
    }
    as_icon(1);
    (void) ShowWindow(window, SW_RESTORE);
    if (!IsZoomed(window)) {
        return 0;
    }
    as_icon(1);
    (void) ShowWindow(window, SW_SHOWNORMAL);
    if (!normal_at(30, 20)) {
        return 0;
    }
    as_icon(1);
    if (!icon_placed(SW_SHOWNORMAL, 0) || !normal_at(50, 30)) {
        return 0;
    }
    as_icon(0);
    if (!icon_placed(SW_SHOWMAXIMIZED, 0) || !IsZoomed(window)) {
        return 0;
    }
    as_icon(0);
    if (!icon_placed(SW_SHOWMINIMIZED, WPF_RESTORETOMAXIMIZED) || !IsIconic(window)) {
        return 0;
    }
    (void) ShowWindow(window, SW_RESTORE);

    return IsZoomed(window);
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
    if (made_minimized_restored()) {
        checks |= APP_GUI_PLACEMENT_MADE_MINIMIZED;
    }
    if (icon_opens_as_asked()) {
        checks |= APP_GUI_PLACEMENT_ICON_OPENS;
    }
    (void) DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
