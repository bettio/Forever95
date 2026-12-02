/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * USER32's calls MFC's DLLs import for windows and the pointer:
 * ShowOwnedPopups hiding an owned popup and showing it again, and ClipCursor
 * keeping the pointer inside a rectangle until it is let go. It reports
 * through its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall IsWindowVisible(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                    long lParam);
__declspec(dllimport) int __stdcall ShowOwnedPopups(void *hWnd, int fShow);
__declspec(dllimport) int __stdcall ClipCursor(const RECT *lpRect);
__declspec(dllimport) int __stdcall SetCursorPos(int X, int Y);
__declspec(dllimport) int __stdcall GetCursorPos(POINT *lpPoint);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_CAPTION 0x00C00000UL
#define SW_SHOWNORMAL 1

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static long __stdcall plain_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static int owned_popups_right(void)
{
    void *owner;
    void *popup;
    int hid;
    int hidden;
    int shown;

    CALL(owner = CreateWindowExA(0, "OwnClass", "Owner", WS_OVERLAPPEDWINDOW, 10, 10, 300, 200, 0,
                                 0, GetModuleHandleA(0), 0));
    CALL(popup = CreateWindowExA(0, "OwnClass", "Popup", WS_POPUP | WS_CAPTION, 50, 50, 120, 80,
                                 owner, 0, GetModuleHandleA(0), 0));
    ShowWindow(owner, SW_SHOWNORMAL);
    ShowWindow(popup, SW_SHOWNORMAL);

    CALL(hid = ShowOwnedPopups(owner, 0));
    hidden = !IsWindowVisible(popup) && IsWindowVisible(owner);
    CALL(ShowOwnedPopups(owner, 1));
    shown = IsWindowVisible(popup);

    CALL(DestroyWindow(owner));

    return hid && hidden && shown;
}

static int clip_cursor_right(void)
{
    RECT inside = {100, 100, 200, 200};
    POINT low;
    POINT high;
    POINT free;
    int clipped;
    int freed;

    CALL(clipped = ClipCursor(&inside));
    CALL(SetCursorPos(10, 10));
    CALL(GetCursorPos(&low));
    CALL(SetCursorPos(500, 400));
    CALL(GetCursorPos(&high));
    CALL(freed = ClipCursor(0));
    CALL(SetCursorPos(10, 10));
    CALL(GetCursorPos(&free));

    return clipped && freed && low.x == 100 && low.y == 100 && high.x == 199 && high.y == 199 &&
           free.x == 10 && free.y == 10;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;

    app_fill(&window_class, 0, sizeof(window_class));
    window_class.lpfnWndProc = (void *) plain_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.lpszClassName = "OwnClass";
    RegisterClassA(&window_class);

    if (owned_popups_right()) {
        checks |= APP_GUI_UWIN_OWNED_POPUPS;
    }
    if (clip_cursor_right()) {
        checks |= APP_GUI_UWIN_CLIP_CURSOR;
    }
    if (stack_balanced) {
        checks |= APP_GUI_UWIN_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
