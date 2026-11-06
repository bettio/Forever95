/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Three rules of showing and hiding Q43USER measured. A static control
 * answers WM_ERASEBKGND with 1. ShowWindow hides a window that is not active
 * with SWP_NOACTIVATE and SWP_NOZORDER, 0x97, and the active one without,
 * 0x83. A window is told its size at its first showing only. It reports
 * what it found in its exit status (ADR-029).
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
    void *hwnd;
    void *hwndInsertAfter;
    int x;
    int y;
    int cx;
    int cy;
    unsigned int flags;
} WINDOWPOS;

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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall GetActiveWindow(void);

#define WM_SIZE 0x0005U
#define WM_ERASEBKGND 0x0014U
#define WM_WINDOWPOSCHANGING 0x0046U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define SW_HIDE 0
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define SWP_HIDEWINDOW 0x0080U

static void *window_a;
static void *window_b;
static unsigned int hidden_a;
static unsigned int hidden_b;
static unsigned long sizes_b;

static long __stdcall window_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_WINDOWPOSCHANGING &&
        (((const WINDOWPOS *) lparam)->flags & SWP_HIDEWINDOW) != 0) {
        if (hwnd == window_a) {
            hidden_a = ((const WINDOWPOS *) lparam)->flags;
        } else if (hwnd == window_b) {
            hidden_b = ((const WINDOWPOS *) lparam)->flags;
        }
    }
    if (message == WM_SIZE && hwnd == window_b) {
        sizes_b++;
    }
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long checks = 0;
    void *label;
    void *dc;
    long erased;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_HIDE";
    RegisterClassA(&window_class);
    window_a = CreateWindowExA(0, "F95_HIDE", "a", WS_OVERLAPPEDWINDOW, 20, 20, 300, 200, 0, 0,
                               GetModuleHandleA(0), 0);
    window_b = CreateWindowExA(0, "F95_HIDE", "b", WS_OVERLAPPEDWINDOW, 340, 20, 280, 200, 0, 0,
                               GetModuleHandleA(0), 0);
    if (window_a == 0 || window_b == 0) {
        ExitProcess(APP_CHECKS_STATUS(0));
    }

    label = CreateWindowExA(0, "STATIC", "label", WS_CHILD | WS_VISIBLE, 10, 10, 80, 20, window_a,
                            0, GetModuleHandleA(0), 0);
    dc = GetDC(label);
    erased = SendMessageA(label, WM_ERASEBKGND, (unsigned int) dc, 0);
    ReleaseDC(label, dc);
    if (label != 0 && erased == 1) {
        checks |= APP_GUI_HIDE_STATIC_ERASE;
    }

    ShowWindow(window_a, SW_SHOW);
    ShowWindow(window_b, SW_SHOW);
    if (GetActiveWindow() == window_b) {
        ShowWindow(window_a, SW_HIDE);
        ShowWindow(window_b, SW_HIDE);
        if (hidden_a == 0x97 && hidden_b == 0x83) {
            checks |= APP_GUI_HIDE_FLAGS;
        }
    }

    ShowWindow(window_b, SW_SHOW);
    if (sizes_b == 1) {
        checks |= APP_GUI_HIDE_SIZE_ONCE;
    }

    DestroyWindow(window_b);
    DestroyWindow(window_a);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
