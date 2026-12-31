/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A menu with nothing in it makes no bar, as on Windows 95: the client begins
 * where it does with no menu, and a program that puts its window by that, as
 * Visual Basic's forms do, puts it in the right place. The client makes room
 * for a first item at DrawMenuBar, and takes the room back at the one after the
 * last item went. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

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

typedef long(__stdcall *WNDPROC)(void *hWnd, unsigned int uMsg, unsigned int wParam, long lParam);

typedef struct
{
    unsigned int style;
    WNDPROC lpfnWndProc;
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
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg, unsigned int wParam,
                                                  long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                                unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall DeleteMenu(void *hMenu, unsigned int uPosition,
                                               unsigned int uFlags);
__declspec(dllimport) int __stdcall SetMenu(void *hWnd, void *hMenu);
__declspec(dllimport) int __stdcall DrawMenuBar(void *hWnd);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);

#define WM_NCHITTEST 0x0084
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VISIBLE 0x10000000UL
#define MF_STRING 0x0000
#define MF_BYPOSITION 0x0400
#define HTCLIENT 1
#define HTMENU 5

#define LEFT 120
#define TOP 80
/* The client's place in the window with no menu, and how much a bar of one row moves it. */
#define FRAME_AND_CAPTION 23
#define BAR 19
#define CLIENT_COLOUR 0x000000FFUL

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    return DefWindowProcA(hwnd, message, wParam, lParam);
}

static void *window_with(void *menu)
{
    void *window = CreateWindowExA(0, "EmptyBar", "Bar", WS_OVERLAPPEDWINDOW | WS_VISIBLE, LEFT,
                                   TOP, 260, 160, 0, menu, GetModuleHandleA(0), 0);

    (void) UpdateWindow(window);

    return window;
}

static int client_top(void *window)
{
    POINT corner = {0, 0};
    RECT all;

    (void) ClientToScreen(window, &corner);
    (void) GetWindowRect(window, &all);

    return (int) (corner.y - all.top);
}

/* What a point of the window is said to be, a few pixels under its caption. */
static long under_caption(void *window)
{
    return SendMessageA(window, WM_NCHITTEST, 0,
                        (long) (((TOP + FRAME_AND_CAPTION + 6) << 16) | (LEFT + 130)));
}

/* Whether the client shows its own colour right from where it begins with no bar. */
static int client_shows(void *window)
{
    void *screen;
    int shows = 1;
    int row;

    (void) UpdateWindow(window);
    screen = GetDC(0);
    for (row = 0; row < BAR; row++) {
        shows = GetPixel(screen, LEFT + 130, TOP + FRAME_AND_CAPTION + row) == CLIENT_COLOUR &&
                shows;
    }
    (void) ReleaseDC(0, screen);

    return shows;
}

static int has_no_bar(void *window)
{
    return client_top(window) == FRAME_AND_CAPTION && under_caption(window) == HTCLIENT;
}

void __stdcall mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    void *menu = CreateMenu();
    void *window;
    unsigned int status = 0;

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.hbrBackground = CreateSolidBrush(CLIENT_COLOUR);
    wc.lpszClassName = "EmptyBar";
    (void) RegisterClassA(&wc);

    window = window_with(menu);
    if (has_no_bar(window) && client_shows(window)) {
        status |= APP_GUI_EMPTY_BAR_MADE;
    }
    (void) DestroyWindow(window);

    menu = CreateMenu();
    window = window_with(0);
    if (SetMenu(window, menu) && has_no_bar(window) && client_shows(window)) {
        status |= APP_GUI_EMPTY_BAR_SET;
    }

    (void) AppendMenuA(menu, MF_STRING, 1, "One");
    if (has_no_bar(window)) {
        status |= APP_GUI_EMPTY_BAR_WAITS;
    }

    (void) DrawMenuBar(window);
    if (client_top(window) == FRAME_AND_CAPTION + BAR && under_caption(window) == HTMENU &&
        !client_shows(window)) {
        status |= APP_GUI_EMPTY_BAR_FILLED;
    }

    (void) DeleteMenu(menu, 0, MF_BYPOSITION);
    (void) DrawMenuBar(window);
    if (has_no_bar(window)) {
        status |= APP_GUI_EMPTY_BAR_EMPTIED;
    }
    (void) DestroyWindow(window);

    ExitProcess(APP_CHECKS_STATUS(status));
}
