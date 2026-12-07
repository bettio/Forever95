/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window's own scroll bars through the calls a program makes on them, each
 * answer the one Q23SCROL had from Windows 95 for the same window: a new
 * bar's state, SetScrollInfo's clamps, a bar hidden by its page and shown
 * again, the client the bars leave, EnableScrollBar's answers and where a
 * point on each bar hits. Then what Q23 never tried: SB_CTL on a window
 * that is no scroll bar, which answers as DefWindowProcA does (Q32SBAR,
 * notbar), a SCROLLINFO of the wrong size, a pointer the program cannot
 * write and a window that is gone; and a SCROLLINFO of the 24 bytes before
 * nTrackPos, which MFC 3.0 passes and Windows 95 takes (SHOTSPA's PA02: its
 * Paint's bars), nothing written past it. One bit per rule that held, with
 * the app_checks signature (ADR-029).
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

typedef struct
{
    unsigned int cbSize;
    unsigned int fMask;
    int nMin;
    int nMax;
    unsigned int nPage;
    int nPos;
    int nTrackPos;
} SCROLLINFO;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_VSCROLL 0x00200000UL
#define WS_HSCROLL 0x00100000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define WM_SIZE 0x0005U
#define WM_NCHITTEST 0x0084U
#define SB_HORZ 0
#define SB_VERT 1
#define SB_CTL 2
#define SB_BOTH 3
#define SIF_RANGE 0x0001U
#define SIF_PAGE 0x0002U
#define SIF_POS 0x0004U
#define SIF_DISABLENOSCROLL 0x0008U
#define SIF_TRACKPOS 0x0010U
#define SIF_ALL (SIF_RANGE | SIF_PAGE | SIF_POS | SIF_TRACKPOS)
#define ESB_ENABLE_BOTH 0
#define ESB_DISABLE_BOTH 3
#define HTHSCROLL 6
#define HTVSCROLL 7
#define HTBOTTOMRIGHT 17
#define KERNEL_ONLY ((void *) 0x1000)

/* Q23SCROL's window: 320 by 240 at 40,40, its client at 44,63 with both bars. */
#define CLIENT_LEFT 44
#define CLIENT_TOP 63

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
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) long __stdcall SendMessageA(void *hWnd, unsigned int Msg,
                                                 unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall SetScrollInfo(void *hWnd, int fnBar, const SCROLLINFO *lpsi,
                                                 int fRedraw);
__declspec(dllimport) int __stdcall GetScrollInfo(void *hWnd, int fnBar, SCROLLINFO *lpsi);
__declspec(dllimport) int __stdcall SetScrollPos(void *hWnd, int nBar, int nPos, int bRedraw);
__declspec(dllimport) int __stdcall GetScrollPos(void *hWnd, int nBar);
__declspec(dllimport) int __stdcall SetScrollRange(void *hWnd, int nBar, int nMinPos,
                                                  int nMaxPos, int bRedraw);
__declspec(dllimport) int __stdcall GetScrollRange(void *hWnd, int nBar, int *lpMinPos,
                                                  int *lpMaxPos);
__declspec(dllimport) int __stdcall ShowScrollBar(void *hWnd, int wBar, int bShow);
__declspec(dllimport) int __stdcall EnableScrollBar(void *hWnd, unsigned int wSBflags,
                                                   unsigned int wArrows);
__declspec(dllimport) unsigned int __stdcall GetDoubleClickTime(void);
__declspec(dllimport) int __stdcall IsZoomed(void *hWnd);

static long sized_width;
static long sized_height;

static long __stdcall window_proc(void *window, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message == WM_SIZE) {
        sized_width = lparam & 0xFFFF;
        sized_height = (lparam >> 16) & 0xFFFF;
    }
    return DefWindowProcA(window, message, wparam, lparam);
}

static SCROLLINFO info_of(void *window, int bar)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = SIF_ALL;
    info.nMin = info.nMax = info.nPos = info.nTrackPos = -7;
    info.nPage = 7;
    GetScrollInfo(window, bar, &info);
    return info;
}

static int info_is(void *window, int bar, int min, int max, unsigned int page, int pos, int track)
{
    SCROLLINFO info = info_of(window, bar);

    return info.nMin == min && info.nMax == max && info.nPage == page && info.nPos == pos &&
           info.nTrackPos == track;
}

static int set(void *window, int bar, unsigned int mask, int min, int max, unsigned int page,
               int pos)
{
    SCROLLINFO info;

    info.cbSize = sizeof(info);
    info.fMask = mask;
    info.nMin = min;
    info.nMax = max;
    info.nPage = page;
    info.nPos = pos;
    info.nTrackPos = 0;
    return SetScrollInfo(window, bar, &info, 1);
}

static int client_is(void *window, long width, long height)
{
    RECT client;

    return GetClientRect(window, &client) && client.right == width && client.bottom == height;
}

static unsigned long check_defaults(void *window)
{
    int low = -1;
    int high = -1;

    if (info_is(window, SB_VERT, 0, 100, 0, 0, 0) && info_is(window, SB_HORZ, 0, 100, 0, 0, 0) &&
        GetScrollRange(window, SB_VERT, &low, &high) && low == 0 && high == 100 &&
        GetScrollPos(window, SB_HORZ) == 0 && GetDoubleClickTime() == 500 && !IsZoomed(window) &&
        client_is(window, 296, 197)) {
        return APP_GUI_SCROLL_DEFAULTS;
    }
    return 0;
}

/* Q23SCROL's range, pos, info, clamp, page0, pagebig, disablenoscroll and restore steps. */
static unsigned long check_rules(void *window)
{
    int ok = SetScrollRange(window, SB_VERT, 0, 50, 1) == 1 &&
             info_is(window, SB_VERT, 0, 50, 0, 0, 0);

    ok = ok && SetScrollPos(window, SB_VERT, 25, 1) == 0 && GetScrollPos(window, SB_VERT) == 25;
    ok = ok && set(window, SB_VERT, SIF_RANGE | SIF_PAGE | SIF_POS, 0, 99, 25, 10) == 10 &&
         info_is(window, SB_VERT, 0, 99, 25, 10, 0);
    ok = ok && set(window, SB_VERT, SIF_POS, 0, 0, 0, 90) == 75;
    ok = ok && set(window, SB_VERT, SIF_PAGE, 0, 0, 0, 0) == 75;
    sized_width = 0;
    ok = ok && set(window, SB_VERT, SIF_PAGE, 0, 0, 100, 0) == 0 &&
         info_is(window, SB_VERT, 0, 99, 100, 0, 0) && client_is(window, 312, 197) &&
         sized_width == 312 && sized_height == 197;
    ok = ok && set(window, SB_VERT, SIF_PAGE | SIF_DISABLENOSCROLL, 0, 0, 100, 0) == 0 &&
         client_is(window, 312, 197);
    ok = ok && set(window, SB_VERT, SIF_ALL, 0, 99, 25, 10) == 10 &&
         info_is(window, SB_VERT, 0, 99, 25, 10, 10) && client_is(window, 296, 197) &&
         sized_width == 296;

    return ok ? APP_GUI_SCROLL_RULES : 0;
}

/* What a bar shown or hidden leaves to paint: only the client it gave back. */
static int owes(void *window, long left, long top, long right, long bottom)
{
    RECT update;
    int any = GetUpdateRect(window, &update, 0);

    if (left == right) {
        return !any;
    }
    return any && update.left == left && update.top == top && update.right == right &&
           update.bottom == bottom;
}

static unsigned long check_shown(void *window)
{
    int ok = owes(window, 0, 0, 0, 0) && SetScrollRange(window, SB_HORZ, 0, 0, 1) &&
             client_is(window, 296, 213) && owes(window, 0, 197, 296, 213) &&
             SetScrollRange(window, SB_HORZ, 0, 100, 1) && client_is(window, 296, 197) &&
             owes(window, 0, 0, 0, 0);

    ok = ok && ShowScrollBar(window, SB_VERT, 0) == 1 && client_is(window, 312, 197);
    ok = ok && ShowScrollBar(window, SB_VERT, 0) == 1 && client_is(window, 312, 197);
    ok = ok && ShowScrollBar(window, SB_BOTH, 0) == 1 && client_is(window, 312, 213) &&
         sized_height == 213;
    ok = ok && ShowScrollBar(window, SB_BOTH, 1) == 1 && client_is(window, 296, 197) &&
         info_is(window, SB_VERT, 0, 99, 25, 10, 10);

    return ok ? APP_GUI_SCROLL_SHOWN : 0;
}

static unsigned long check_enable(void *window)
{
    if (EnableScrollBar(window, SB_VERT, ESB_DISABLE_BOTH) == 1 &&
        EnableScrollBar(window, SB_VERT, ESB_DISABLE_BOTH) == 0 &&
        EnableScrollBar(window, SB_VERT, ESB_ENABLE_BOTH) == 1 &&
        EnableScrollBar(window, SB_BOTH, ESB_ENABLE_BOTH) == 0) {
        return APP_GUI_SCROLL_ENABLE;
    }
    return 0;
}

static long hit(void *window, long x, long y)
{
    return SendMessageA(window, WM_NCHITTEST, 0, (y << 16) | (x & 0xFFFF));
}

static unsigned long check_hits(void *window)
{
    if (hit(window, CLIENT_LEFT + 296 + 8, CLIENT_TOP + 90) == HTVSCROLL &&
        hit(window, CLIENT_LEFT + 296 - 1, CLIENT_TOP + 90) == 1 &&
        hit(window, CLIENT_LEFT + 120, CLIENT_TOP + 197 + 8) == HTHSCROLL &&
        hit(window, CLIENT_LEFT + 296 + 8, CLIENT_TOP + 197 + 8) == HTBOTTOMRIGHT) {
        return APP_GUI_SCROLL_HITS;
    }
    return 0;
}

static unsigned long check_refused(void *window, void *gone)
{
    SCROLLINFO short_info;
    int low = -1;
    int high = -1;
    int ok;

    short_info.cbSize = sizeof(short_info) - 8;
    short_info.fMask = SIF_POS;
    short_info.nPos = 50;
    ok = SetScrollInfo(window, SB_VERT, &short_info, 1) == 0 &&
         GetScrollPos(window, SB_VERT) == 10 && !GetScrollInfo(window, SB_VERT, &short_info);
    ok = ok && SetScrollPos(window, SB_CTL, 5, 1) == 0 && GetScrollPos(window, SB_CTL) == 0 &&
         GetScrollRange(window, SB_CTL, &low, &high) && low == 0 && high == 0;
    ok = ok && !GetScrollInfo(window, SB_VERT, (SCROLLINFO *) KERNEL_ONLY) &&
         !GetScrollRange(window, SB_VERT, (int *) KERNEL_ONLY, &high);
    ok = ok && GetScrollPos(gone, SB_VERT) == 0 && !ShowScrollBar(gone, SB_VERT, 1) &&
         !EnableScrollBar(gone, SB_BOTH, ESB_DISABLE_BOTH) && !IsZoomed(gone);

    return ok ? APP_GUI_SCROLL_REFUSED : 0;
}

static unsigned long check_old_size(void *window)
{
    SCROLLINFO old;
    int ok = SetScrollRange(window, SB_HORZ, 0, 0, 1) && client_is(window, 296, 213);

    old.cbSize = sizeof(old) - 4;
    old.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    old.nMin = 0;
    old.nMax = 99;
    old.nPage = 10;
    old.nPos = 30;
    old.nTrackPos = 0x5A5A;
    ok = ok && SetScrollInfo(window, SB_HORZ, &old, 1) == 30 && client_is(window, 296, 197);
    old.nMax = -1;
    old.nPage = 0;
    old.nPos = -1;
    ok = ok && GetScrollInfo(window, SB_HORZ, &old) && old.nMax == 99 && old.nPage == 10 &&
         old.nPos == 30 && old.nTrackPos == 0x5A5A;

    return ok ? APP_GUI_SCROLL_OLD_SIZE : 0;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;
    void *gone;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) window_proc;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_SCROLL";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_SCROLL", "scroll",
                             WS_OVERLAPPEDWINDOW | WS_VSCROLL | WS_HSCROLL, 40, 40, 320, 240, 0, 0,
                             GetModuleHandleA(0), 0);
    gone = CreateWindowExA(0, "F95_SCROLL", "gone", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, 0, 0,
                           GetModuleHandleA(0), 0);

    if (window != 0 && gone != 0) {
        DestroyWindow(gone);
        ShowWindow(window, SW_SHOW);
        UpdateWindow(window);
        bits |= check_defaults(window);
        bits |= check_rules(window);
        bits |= check_shown(window);
        bits |= check_enable(window);
        bits |= check_hits(window);
        bits |= check_refused(window, gone);
        bits |= check_old_size(window);
        DestroyWindow(window);
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
