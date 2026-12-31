/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The topmost program: a topmost window stays over windows made or raised
 * after it, a window enters and leaves the band through SetWindowPos, a
 * window a topmost one owns is topmost too, and a topmost window put at the
 * bottom stops being one (ADR-187). A deferral takes a window and the one it
 * owns into the band and out of it, as a player does for "always on top". One
 * that leaves the band goes under the windows there, which then owe what it
 * covered of them. It reports in its exit status (ADR-029).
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
    long x;
    long y;
} POINT;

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
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetTopWindow(void *hWnd);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetWindow(void *hWnd, unsigned int uCmd);
__declspec(dllimport) long __stdcall GetWindowLongA(void *hWnd, int nIndex);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                int cx, int cy, unsigned int uFlags);
__declspec(dllimport) void *__stdcall BeginDeferWindowPos(int nNumWindows);
__declspec(dllimport) void *__stdcall DeferWindowPos(void *hWinPosInfo, void *hWnd,
                                                     void *hWndInsertAfter, int x, int y, int cx,
                                                     int cy, unsigned int uFlags);
__declspec(dllimport) int __stdcall EndDeferWindowPos(void *hWinPosInfo);
__declspec(dllimport) void *__stdcall SetActiveWindow(void *hWnd);
__declspec(dllimport) void *__stdcall WindowFromPoint(POINT Point);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_BORDER 0x00800000UL
#define WS_VISIBLE 0x10000000UL
#define WS_EX_TOPMOST 0x00000008UL
#define GWL_EXSTYLE (-20)
#define GW_HWNDNEXT 2U
#define HWND_TOP ((void *) 0)
#define HWND_BOTTOM ((void *) 1)
#define HWND_TOPMOST ((void *) -1)
#define HWND_NOTOPMOST ((void *) -2)
#define SWP_NOSIZE 0x0001U
#define SWP_NOMOVE 0x0002U
#define SWP_NOZORDER 0x0004U
#define SWP_NOACTIVATE 0x0010U

void mainCRTStartup(void);

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wparam, long lparam)
{
    return DefWindowProcA(hwnd, message, wparam, lparam);
}

static void *make(unsigned long ex_style, unsigned long style, void *owner, int x, int y)
{
    return CreateWindowExA(ex_style, "Topmost", "TOPMOST", style | WS_VISIBLE, x, y, 200, 120,
                           owner, 0, GetModuleHandleA(0), 0);
}

static int topmost(void *window)
{
    return (GetWindowLongA(window, GWL_EXSTYLE) & WS_EX_TOPMOST) != 0;
}

/* The first three windows of the desktop, from the top. */
static int order_is(void *first, void *second, void *third)
{
    void *top = GetTopWindow(0);
    void *next = top != 0 ? GetWindow(top, GW_HWNDNEXT) : 0;

    return top == first && next == second && GetWindow(next, GW_HWNDNEXT) == third;
}

/* Two windows placed together, the owner first, both after @p after. */
static int defer(void *owner, void *owned, void *after, unsigned int flags)
{
    void *gathered = BeginDeferWindowPos(2);

    gathered = DeferWindowPos(gathered, owner, after, 180, 100, 200, 120, SWP_NOACTIVATE | flags);
    gathered = DeferWindowPos(gathered, owned, after, 200, 140, 200, 120, SWP_NOACTIVATE | flags);

    return gathered != 0 && EndDeferWindowPos(gathered);
}

/* Into the band over @p band, out of it to the top of the others, in place and moved. */
static int band_deferred(void *band, void *plain)
{
    void *owner = make(0, WS_POPUP | WS_BORDER, 0, 180, 180);
    void *owned = make(0, WS_POPUP | WS_BORDER, owner, 200, 200);
    POINT there = {210, 110};
    int right = order_is(band, owned, owner);

    right = right && defer(owner, owned, HWND_TOPMOST, SWP_NOMOVE | SWP_NOSIZE) &&
            topmost(owner) && topmost(owned) && order_is(owned, owner, band);
    right = right && SetWindowPos(plain, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE) &&
            order_is(owned, owner, band);
    right = right && defer(owner, owned, HWND_NOTOPMOST, SWP_NOMOVE | SWP_NOSIZE) &&
            !topmost(owner) && !topmost(owned) && order_is(band, owned, owner);
    right = right && defer(owner, owned, HWND_TOPMOST, 0) && topmost(owner) &&
            order_is(owned, owner, band) && WindowFromPoint(there) == owner;
    /* Told not to change the order, neither is taken out of the band. */
    right = right && defer(owner, owned, HWND_NOTOPMOST, SWP_NOZORDER) && topmost(owner) &&
            order_is(owned, owner, band);

    return DestroyWindow(owner) && right;
}

/* Whether a window owes this much of its client, and, painted, owes nothing more. */
static int owes(void *window, long left, long top, long right, long bottom)
{
    RECT update;
    int right_part = GetUpdateRect(window, &update, 0) && update.left == left &&
                     update.top == top && update.right == right && update.bottom == bottom;

    UpdateWindow(window);

    return right_part && !GetUpdateRect(window, 0, 0);
}

/*
 * A window over another of the band leaves it: where it was, and then for
 * another place, as a program that leaves the whole screen does under the
 * taskbar. The other comes to show what it hid.
 */
static int left_right(void)
{
    void *under = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER, 0, 300, 200);
    void *over = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER, 0, 320, 210);
    int right;

    UpdateWindow(under);
    UpdateWindow(over);
    right = !GetUpdateRect(under, 0, 0) &&
            SetWindowPos(over, HWND_NOTOPMOST, 0, 0, 0, 0,
                         SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
            owes(under, 19, 9, 198, 118);

    SetWindowPos(over, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    UpdateWindow(over);
    right = right && !GetUpdateRect(under, 0, 0) &&
            SetWindowPos(over, HWND_NOTOPMOST, 20, 300, 90, 80, SWP_NOACTIVATE) &&
            owes(under, 19, 9, 198, 118);
    DestroyWindow(over);
    DestroyWindow(under);

    return right;
}

void mainCRTStartup(void)
{
    WNDCLASSA class_info = {0, (void *) procedure, 0, 0, 0, 0, 0, 0, 0, "Topmost"};
    unsigned long checks = 0;
    POINT overlap = {150, 150};

    class_info.hInstance = GetModuleHandleA(0);
    RegisterClassA(&class_info);

    void *band = make(WS_EX_TOPMOST, WS_POPUP | WS_BORDER, 0, 100, 100);
    void *plain = make(0, WS_OVERLAPPEDWINDOW, 0, 120, 120);

    if (band != 0 && plain != 0 && topmost(band) && !topmost(plain) &&
        GetTopWindow(0) == band && WindowFromPoint(overlap) == band) {
        /* A topmost window made hidden is on top of the band before it ever shows. */
        void *unseen = CreateWindowExA(WS_EX_TOPMOST, "Topmost", "UNSEEN", WS_POPUP, 0, 0, 10, 10, 0,
                                       0, GetModuleHandleA(0), 0);

        if (unseen != 0 && GetTopWindow(0) == unseen && DestroyWindow(unseen) &&
            GetTopWindow(0) == band) {
            checks |= APP_TOPMOST_CREATE;
        }
    }

    SetActiveWindow(plain);
    SetWindowPos(plain, HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
    if (GetTopWindow(0) == band && GetWindow(band, GW_HWNDNEXT) == plain) {
        checks |= APP_TOPMOST_RAISE;
    }

    void *other = make(0, WS_OVERLAPPEDWINDOW, 0, 140, 140);

    if (order_is(band, other, plain) &&
        SetWindowPos(other, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
        topmost(other) && order_is(other, band, plain) &&
        SetWindowPos(other, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
        !topmost(other) && order_is(band, other, plain) &&
        SetWindowPos(plain, HWND_NOTOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
        order_is(band, other, plain)) {
        checks |= APP_TOPMOST_SET;
    }

    void *owned = make(0, WS_POPUP | WS_BORDER, band, 160, 160);

    if (owned != 0 && topmost(owned) && order_is(owned, band, other)) {
        checks |= APP_TOPMOST_OWNED;
    }

    SetWindowLongA(band, GWL_EXSTYLE, 0);
    if (topmost(band)) {
        checks |= APP_TOPMOST_LONG;
    }

    /* One of a family put at the bottom takes them all there, and out of the band (Q121ORD). */
    if (SetWindowPos(owned, HWND_BOTTOM, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE) &&
        !topmost(owned) && !topmost(band) && GetWindow(owned, GW_HWNDNEXT) == band &&
        GetWindow(band, GW_HWNDNEXT) == 0) {
        checks |= APP_TOPMOST_BOTTOM;
    }
    DestroyWindow(owned);
    SetWindowPos(band, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    if (band_deferred(band, plain)) {
        checks |= APP_TOPMOST_DEFERRED;
    }
    if (left_right()) {
        checks |= APP_TOPMOST_LEFT;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
