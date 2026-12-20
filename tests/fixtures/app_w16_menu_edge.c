/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The frame 16-bit Solitaire makes, made by a 32-bit program (ADR-516):
 * WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN with WS_EX_CLIENTEDGE and a menu bar,
 * sized by AdjustWindowRectEx for a client of 300 by 200, and beside it the
 * same frame with no client edge. Windows 95 lays the bar across the frame and
 * the client edge around what is below the bar (the w16-games run): the
 * client where the frame's, the caption's, the bar's and the edge's sizes put
 * it, the bar's first and last rows answering HTMENU, and the frame's pixels
 * at the bar's right end and at the edge's top right corner as Windows 95
 * drew them. It reports in its exit status (ADR-029).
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
    void *hwnd;
    unsigned int message;
    unsigned int wParam;
    long lParam;
    unsigned long time;
    POINT pt;
} MSG;

typedef long(__stdcall *WNDPROC)(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam);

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

__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hwnd, unsigned int message,
                                                   unsigned int wparam, long lparam);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int x, int y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall AdjustWindowRectEx(RECT *lpRect, unsigned long dwStyle,
                                                      int bMenu, unsigned long dwExStyle);
__declspec(dllimport) void *__stdcall CreateMenu(void);
__declspec(dllimport) int __stdcall AppendMenuA(void *hMenu, unsigned int uFlags,
                                               unsigned int uIDNewItem, const char *lpNewItem);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetWindowRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall ClientToScreen(void *hWnd, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetSystemMetrics(int nIndex);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall PeekMessageA(MSG *lpMsg, void *hWnd, unsigned int min,
                                                unsigned int max, unsigned int remove);
__declspec(dllimport) long __stdcall DispatchMessageA(const MSG *lpMsg);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CLIPCHILDREN 0x02000000UL
#define WS_EX_CLIENTEDGE 0x00000200UL
#define MF_STRING 0x0000U
#define SW_SHOWNORMAL 1
#define PM_REMOVE 0x0001U
#define WM_NCHITTEST 0x0084U
#define HTMENU 5
#define SM_CYCAPTION 4
#define SM_CYMENU 15
#define SM_CXFRAME 32
#define SM_CYFRAME 33
#define SM_CXEDGE 45
#define SM_CYEDGE 46
#define CLIENT_WIDTH 300
#define CLIENT_HEIGHT 200
#define GREEN 0x00008000UL
#define FACE 0x00C0C0C0UL
#define SHADOW 0x00808080UL
#define DARK 0x00000000UL
#define LIGHT 0x00DFDFDFUL
#define WHITE 0x00FFFFFFUL
/* How long the windows are given to paint before their pixels are read. */
#define SETTLE 600UL

void mainCRTStartup(void);

static long __stdcall frame_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                 long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* One of the two frames, its client CLIENT_WIDTH by CLIENT_HEIGHT, at @p x, @p y. */
static void *frame(unsigned long ex_style, int x, int y)
{
    RECT size = {0, 0, CLIENT_WIDTH, CLIENT_HEIGHT};
    void *menu = CreateMenu();
    void *window;

    (void) AppendMenuA(menu, MF_STRING, 1, "&Game");
    (void) AppendMenuA(menu, MF_STRING, 2, "&Help");
    (void) AdjustWindowRectEx(&size, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 1, ex_style);
    window = CreateWindowExA(ex_style, "menu_edge", "Menu edge", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                             x, y, size.right - size.left, size.bottom - size.top, 0, menu, 0, 0);
    if (window != 0) {
        (void) ShowWindow(window, SW_SHOWNORMAL);
        (void) UpdateWindow(window);
    }

    return window;
}

/* Whether the client is CLIENT_WIDTH by CLIENT_HEIGHT where the frame's parts put it. */
static int placed(void *window, int edge)
{
    RECT client;
    RECT outer;
    POINT origin = {0, 0};

    if (window == 0 || !GetClientRect(window, &client) || !GetWindowRect(window, &outer) ||
        !ClientToScreen(window, &origin)) {
        return 0;
    }

    return client.left == 0 && client.top == 0 && client.right == CLIENT_WIDTH &&
           client.bottom == CLIENT_HEIGHT &&
           origin.x == outer.left + GetSystemMetrics(SM_CXFRAME) +
                           (edge ? GetSystemMetrics(SM_CXEDGE) : 0) &&
           origin.y == outer.top + GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION) +
                           GetSystemMetrics(SM_CYMENU) + (edge ? GetSystemMetrics(SM_CYEDGE) : 0);
}

/* Whether the bar's first and last rows, in the middle, answer HTMENU. */
static int bar_hit(void *window)
{
    RECT outer;
    long x;
    long top;

    if (!GetWindowRect(window, &outer)) {
        return 0;
    }
    x = (outer.left + outer.right) / 2;
    top = outer.top + GetSystemMetrics(SM_CYFRAME) + GetSystemMetrics(SM_CYCAPTION);

    return SendMessageA(window, WM_NCHITTEST, 0, (top << 16) | (x & 0xFFFF)) == HTMENU &&
           SendMessageA(window, WM_NCHITTEST, 0,
                        ((top + GetSystemMetrics(SM_CYMENU) - 1) << 16) | (x & 0xFFFF)) == HTMENU;
}

/*
 * Whether the edge's top lines lie on the two rows above the client, below
 * the bar's last row, with its right side starting on them, as Windows 95
 * drew Solitaire's: the outer line shadow grey with the outer right line's
 * white at its end, the inner line black with the inner right line's light
 * grey at its end, the bar's face above them to its right end.
 */
static int corner(void *window)
{
    POINT origin = {0, 0};
    void *screen;
    long right;
    long middle;
    int drawn;

    if (!ClientToScreen(window, &origin)) {
        return 0;
    }
    right = origin.x + CLIENT_WIDTH;
    middle = origin.x + CLIENT_WIDTH / 2;
    screen = GetDC(0);
    drawn = GetPixel(screen, middle, origin.y - 3) == FACE &&
            GetPixel(screen, right + 1, origin.y - 3) == FACE &&
            GetPixel(screen, middle, origin.y - 2) == SHADOW &&
            GetPixel(screen, right, origin.y - 2) == SHADOW &&
            GetPixel(screen, right + 1, origin.y - 2) == WHITE &&
            GetPixel(screen, middle, origin.y - 1) == DARK &&
            GetPixel(screen, right, origin.y - 1) == LIGHT &&
            GetPixel(screen, right + 1, origin.y - 1) == WHITE &&
            GetPixel(screen, middle, origin.y) == GREEN;
    (void) ReleaseDC(0, screen);

    return drawn;
}

/* The messages the windows' painting needs, for a while. */
static void settle(void)
{
    unsigned long start = GetTickCount();
    MSG message;

    while (GetTickCount() - start < SETTLE) {
        while (PeekMessageA(&message, 0, 0, 0, PM_REMOVE)) {
            (void) DispatchMessageA(&message);
        }
        Sleep(20);
    }
}

void mainCRTStartup(void)
{
    WNDCLASSA kind = {0, frame_proc, 0, 0, 0, 0, 0, 0, 0, "menu_edge"};
    unsigned long checks = 0;
    void *edged;
    void *bare;

    kind.hbrBackground = CreateSolidBrush(GREEN);
    if (RegisterClassA(&kind) != 0) {
        edged = frame(WS_EX_CLIENTEDGE, 20, 20);
        bare = frame(0, 330, 20);
        settle();
        if (placed(edged, 1)) {
            checks |= APP_W16_MENU_EDGE_CLIENT;
        }
        if (edged != 0 && bar_hit(edged)) {
            checks |= APP_W16_MENU_EDGE_HIT;
        }
        if (edged != 0 && corner(edged)) {
            checks |= APP_W16_MENU_EDGE_CORNER;
        }
        if (placed(bare, 0) && bar_hit(bare)) {
            checks |= APP_W16_MENU_EDGE_BARE;
        }
        if (edged != 0) {
            (void) DestroyWindow(edged);
        }
        if (bare != 0) {
            (void) DestroyWindow(bare);
        }
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
