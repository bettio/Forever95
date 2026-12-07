/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A child put at the bottom of its siblings by SetWindowPos(HWND_BOTTOM),
 * neither moved nor sized, as MFC puts WordPad's view under its ruler, which
 * overlaps it and so covers the view's top edge (run 12's WordPad shots). Two
 * children that clip each other overlap; the first made, on top, is lowered:
 * the other is then the parent's first child and shows in their overlap. It
 * reports through its exit status (ADR-029).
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

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CHILD 0x40000000UL
#define WS_CLIPSIBLINGS 0x04000000UL
#define GW_CHILD 5U
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOACTIVATE 0x0010U
#define HWND_BOTTOM ((void *) 1)
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_ORDER"};
    WNDCLASSA red_kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_RED"};
    WNDCLASSA blue_kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_BLUE"};
    unsigned long checks = 0;
    void *parent;
    void *first;
    void *second;
    void *screen;
    RECT place;
    unsigned long colour;

    red_kind.hbrBackground = CreateSolidBrush(RED);
    blue_kind.hbrBackground = CreateSolidBrush(BLUE);
    (void) RegisterClassA(&kind);
    (void) RegisterClassA(&red_kind);
    (void) RegisterClassA(&blue_kind);
    parent = CreateWindowExA(0, "F95_ORDER", "Order", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             240, 160, 0, 0, GetModuleHandleA(0), 0);
    first = CreateWindowExA(0, "F95_RED", "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 10, 10,
                            100, 50, parent, 0, GetModuleHandleA(0), 0);
    second = CreateWindowExA(0, "F95_BLUE", "", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 10, 50,
                             100, 50, parent, 0, GetModuleHandleA(0), 0);
    if (parent == 0 || first == 0 || second == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    UpdateWindow(parent);
    if (GetWindow(parent, GW_CHILD) == first) {
        checks |= APP_GUI_CHILD_ORDER_MADE;
    }

    (void) SetWindowPos(first, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOSIZE | SWP_NOMOVE | SWP_NOACTIVATE);
    if (GetWindow(parent, GW_CHILD) == second) {
        checks |= APP_GUI_CHILD_ORDER_LOWERED;
    }
    UpdateWindow(parent);
    UpdateWindow(second);
    GetWindowRect(first, &place);
    screen = GetDC(0);
    colour = GetPixel(screen, place.left + 50, place.bottom - 5);
    ReleaseDC(0, screen);
    if (colour == BLUE) {
        checks |= APP_GUI_CHILD_ORDER_SHOWN;
    }

    (void) DestroyWindow(parent);
    (void) DeleteObject(red_kind.hbrBackground);
    (void) DeleteObject(blue_kind.hbrBackground);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
