/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * An SS_SIMPLE static with no text paints nothing, so what its parent paints
 * under it shows: the Color box draws its colour matrix inside one, and
 * Windows 95 showed the matrix (run 12's PA34). A static with text is still
 * drawn on its ground. It reports through its exit status (ADR-029).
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
#define SS_SIMPLE 0x0000000BUL
#define RED 0x000000FFUL

/* The middle of a window on the screen, once its parent has painted. */
static unsigned long middle_of(void *window)
{
    RECT place;
    void *screen = GetDC(0);
    unsigned long colour;

    GetWindowRect(window, &place);
    colour = GetPixel(screen, (place.left + place.right) / 2, (place.top + place.bottom) / 2);
    ReleaseDC(0, screen);

    return colour;
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, DefWindowProcA, 0, 0, GetModuleHandleA(0), 0, 0, 0, 0, "F95_UNDER"};
    unsigned long checks = 0;
    void *parent;
    void *empty;
    void *labelled;

    kind.hbrBackground = CreateSolidBrush(RED);
    (void) RegisterClassA(&kind);
    parent = CreateWindowExA(0, "F95_UNDER", "Under", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             240, 160, 0, 0, GetModuleHandleA(0), 0);
    empty = CreateWindowExA(0, "Static", "", WS_CHILD | WS_VISIBLE | SS_SIMPLE, 10, 10, 60, 40,
                            parent, 0, GetModuleHandleA(0), 0);
    labelled = CreateWindowExA(0, "Static", "Words", WS_CHILD | WS_VISIBLE | SS_SIMPLE, 100, 10,
                               60, 40, parent, 0, GetModuleHandleA(0), 0);
    if (parent == 0 || empty == 0 || labelled == 0) {
        ExitProcess(APP_CHECKS_STATUS(checks));
    }
    UpdateWindow(parent);
    UpdateWindow(empty);
    UpdateWindow(labelled);
    if (middle_of(empty) == RED) {
        checks |= APP_GUI_SIMPLE_STATIC_EMPTY;
    }
    if (middle_of(labelled) != RED) {
        checks |= APP_GUI_SIMPLE_STATIC_LABELLED;
    }
    (void) DestroyWindow(parent);
    (void) DeleteObject(kind.hbrBackground);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
