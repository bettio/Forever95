/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A window destroyed after it was given a new place and before its turn to
 * take it. Three children are placed at once, and the first, asked about its
 * own place, destroys the second: that one is left out, and the first and the
 * third go where they were put, in a parent that clips its children or not. A
 * window maximized destroys itself as its caption asks for its title: the
 * call returns, and the program goes on. All of it is PROVISIONAL: Windows 95
 * was never measured doing any of it.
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) void *__stdcall BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) void *__stdcall DeferWindowPos(void *hWinPosInfo, void *hWnd,
                                                    void *hWndInsertAfter, int x, int y, int cx,
                                                    int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall EndDeferWindowPos(void *hWinPosInfo);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);

#define WM_GETTEXT 0x000DU
#define WM_GETMINMAXINFO 0x0024U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define SW_SHOWMAXIMIZED 3
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U
#define COLOR_WINDOW 5

#define CLASS_NAME "F95_PLACED_GONE"
#define CHILDREN 3
#define PLACED_LEFT 120

static void *children[CHILDREN];
/* What the first child destroys the next time it is asked about its place. */
static void *doomed;
/* The window being maximized, and whether it was asked how large it may be. */
static void *maximizing;
static int asked_limits;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_WINDOWPOSCHANGING && hwnd == children[0] && doomed != 0) {
        void *gone = doomed;

        doomed = 0;
        DestroyWindow(gone);
    }
    if (hwnd == maximizing && hwnd != 0) {
        if (message == WM_GETMINMAXINFO) {
            asked_limits = 1;
        } else if (message == WM_GETTEXT && asked_limits) {
            maximizing = 0;
            DestroyWindow(hwnd);
            return 0;
        }
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int placed(void *hwnd)
{
    RECT rect;

    return GetWindowRect(hwnd, &rect) && rect.left == PLACED_LEFT;
}

/* The parent has no frame and is at the screen's corner: its client is the screen's. */
static int others_placed(unsigned long clips)
{
    void *instance = GetModuleHandleA(0);
    void *parent = CreateWindowExA(0, CLASS_NAME, "parent", WS_POPUP | WS_VISIBLE | clips, 0, 0,
                                   300, 200, 0, 0, instance, 0);
    void *deferral = BeginDeferWindowPos(CHILDREN);
    int answer;
    int index;

    for (index = 0; index < CHILDREN; index++) {
        children[index] = CreateWindowExA(0, CLASS_NAME, "child", WS_CHILD | WS_VISIBLE, 10,
                                          10 + 40 * index, 60, 30, parent, 0, instance, 0);
        deferral = DeferWindowPos(deferral, children[index], 0, PLACED_LEFT, 10 + 40 * index, 60,
                                  30, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    doomed = children[1];
    EndDeferWindowPos(deferral);

    answer = doomed == 0 && !IsWindow(children[1]) && placed(children[0]) && placed(children[2]);
    DestroyWindow(parent);

    return answer;
}

static int gone_while_maximized(void)
{
    void *window = CreateWindowExA(0, CLASS_NAME, "maximized", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                   40, 40, 200, 120, 0, 0, GetModuleHandleA(0), 0);

    maximizing = window;
    ShowWindow(window, SW_SHOWMAXIMIZED);

    return window != 0 && maximizing == 0 && !IsWindow(window);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;

    window_class.lpfnWndProc = (void *) window_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszClassName = CLASS_NAME;
    RegisterClassA(&window_class);

    if (others_placed(0)) {
        checks |= APP_PLACED_GONE_OTHERS;
    }
    if (others_placed(WS_CLIPCHILDREN)) {
        checks |= APP_PLACED_GONE_CLIPPED;
    }
    if (gone_while_maximized()) {
        checks |= APP_PLACED_GONE_MAXIMIZED;
    }
    ExitProcess(APP_CHECKS_STATUS(checks));
}
