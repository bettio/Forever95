/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A child destroyed from its parent's WM_DESTROY, as MFC destroys its
 * control bars from its frame's: the child and its own child go at once,
 * each told WM_DESTROY and WM_NCDESTROY once; the parent's other child is
 * told after, as the family goes on; the parent itself cannot be destroyed
 * again meanwhile. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
__declspec(dllimport) int __stdcall IsWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WM_DESTROY 0x0002U
#define WM_NCDESTROY 0x0082U

enum
{
    Parent,
    Child,
    Grandchild,
    Sibling,
    Windows,
};

static void *windows[Windows];
static unsigned int events[16];
static int counted;
static int destroyed_child = -1;
static int destroyed_parent_again = -1;

static int which(void *hwnd)
{
    for (int index = 0; index < Windows; index++) {
        if (windows[index] == hwnd) {
            return index;
        }
    }

    return Windows;
}

/* Each event as the window's number and 1 for WM_DESTROY, 2 for WM_NCDESTROY. */
static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    if ((message == WM_DESTROY || message == WM_NCDESTROY) && counted < 16) {
        events[counted++] = (unsigned int) which(hwnd) * 10U + (message == WM_DESTROY ? 1U : 2U);
    }
    if (message == WM_DESTROY && hwnd == windows[Parent]) {
        destroyed_child = DestroyWindow(windows[Child]);
        destroyed_parent_again = DestroyWindow(windows[Parent]);
    }

    return DefWindowProcA(hwnd, message, wParam, lParam);
}

void mainCRTStartup(void)
{
    static const unsigned int expected[] = {
        Parent * 10 + 1,     Child * 10 + 1,  Grandchild * 10 + 1, Grandchild * 10 + 2,
        Child * 10 + 2,      Sibling * 10 + 1, Sibling * 10 + 2,   Parent * 10 + 2,
    };
    WNDCLASSA kind = {0, procedure, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_FAMILY"};
    unsigned long checks = 0;
    int same = 1;

    (void) RegisterClassA(&kind);
    windows[Parent] = CreateWindowExA(0, "F95_FAMILY", "Family", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                                      10, 10, 200, 150, 0, 0, GetModuleHandleA(0), 0);
    windows[Child] = CreateWindowExA(0, "F95_FAMILY", "", WS_CHILD | WS_VISIBLE, 0, 0, 50, 50,
                                     windows[Parent], 0, GetModuleHandleA(0), 0);
    windows[Grandchild] = CreateWindowExA(0, "F95_FAMILY", "", WS_CHILD | WS_VISIBLE, 0, 0, 20, 20,
                                          windows[Child], 0, GetModuleHandleA(0), 0);
    windows[Sibling] = CreateWindowExA(0, "F95_FAMILY", "", WS_CHILD | WS_VISIBLE, 60, 0, 50, 50,
                                       windows[Parent], 0, GetModuleHandleA(0), 0);

    if (DestroyWindow(windows[Parent]) && destroyed_child == 1 && destroyed_parent_again == 0) {
        checks |= APP_GUI_FAMILY_INSIDE;
    }
    same = counted == (int) (sizeof(expected) / sizeof(expected[0]));
    for (int index = 0; same && index < counted; index++) {
        same = events[index] == expected[index];
    }
    if (same) {
        checks |= APP_GUI_FAMILY_ORDER;
    }
    if (!IsWindow(windows[Parent]) && !IsWindow(windows[Child]) &&
        !IsWindow(windows[Grandchild]) && !IsWindow(windows[Sibling])) {
        checks |= APP_GUI_FAMILY_GONE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
