/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A window's DC that is held while the window changes, as Windows 95 has it:
 * the DC goes with the window. Its (0, 0) and what it covers follow a move, a
 * new size, a new frame and a parent's move, and the program's clip region
 * goes along; what the window system allows it, an update region or one given
 * to GetDCEx, and what it leaves out, stay where they are on the screen. A form that takes its DC before
 * it is moved to the middle and shown, and keeps it, draws with it for ever.
 * Each check fills through the DC and then looks at the screen's own pixels.
 * It reports through its exit status (ADR-029).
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
    void *hdc;
    int fErase;
    RECT rcPaint;
    int fRestore;
    int fIncUpdate;
    unsigned char rgbReserved[32];
} PAINTSTRUCT;

typedef struct
{
    unsigned int style;
    long(__stdcall *lpfnWndProc)(void *hWnd, unsigned int uMsg, unsigned int wParam, long lParam);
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
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall SetWindowPos(void *hWnd, void *hWndInsertAfter, int X, int Y,
                                                 int cx, int cy, unsigned int uFlags);
__declspec(dllimport) long __stdcall SetWindowLongA(void *hWnd, int nIndex, long dwNewLong);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) void *__stdcall GetDCEx(void *hWnd, void *hrgnClip, unsigned long flags);
__declspec(dllimport) void *__stdcall GetWindowDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall BeginPaint(void *hWnd, PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall EndPaint(void *hWnd, const PAINTSTRUCT *lpPaint);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall GetClipBox(void *hdc, RECT *lprc);
__declspec(dllimport) void *__stdcall CreateRectRgn(int x1, int y1, int x2, int y2);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);

#define WM_PAINT 0x000F
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define WS_CAPTION 0x00C00000UL
#define GWL_STYLE (-16)
#define SW_SHOWNA 8
#define SWP_NOSIZE 0x0001
#define SWP_NOMOVE 0x0002
#define SWP_NOZORDER 0x0004
#define SWP_NOACTIVATE 0x0010
#define SWP_FRAMECHANGED 0x0020
#define DCX_CACHE 0x0002UL
#define DCX_PARENTCLIP 0x0020UL
#define DCX_EXCLUDERGN 0x0040UL
#define DCX_INTERSECTRGN 0x0080UL
#define SIMPLEREGION 2

#define CLASS "HeldDc"
#define FAR 400

static unsigned long ink = 0x0040A000UL;

static void *window_at(unsigned long style, int x, int y, int width, int height, void *parent)
{
    return CreateWindowExA(0, CLASS, 0, style, x, y, width, height, parent, 0, GetModuleHandleA(0),
                           0);
}

static void move(void *hwnd, int x, int y)
{
    (void) SetWindowPos(hwnd, 0, x, y, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

static void size(void *hwnd, int width, int height)
{
    (void) SetWindowPos(hwnd, 0, 0, 0, width, height, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

/* A new colour over far more than the window, so that only the DC's own limits show. */
static void fill(void *dc)
{
    RECT all = {-FAR, -FAR, FAR, FAR};
    void *brush;

    ink += 0x00030005UL;
    brush = CreateSolidBrush(ink);
    (void) FillRect(dc, &all, brush);
    (void) DeleteObject(brush);
}

/* Whether the last fill's colour is on these pixels of the screen, and on none around them. */
static int shows(int left, int top, int right, int bottom)
{
    void *screen = GetDC(0);
    int middle_x = (left + right) / 2;
    int middle_y = (top + bottom) / 2;
    int there = GetPixel(screen, left, top) == ink && GetPixel(screen, right - 1, top) == ink &&
                GetPixel(screen, left, bottom - 1) == ink &&
                GetPixel(screen, right - 1, bottom - 1) == ink &&
                GetPixel(screen, middle_x, middle_y) == ink;
    int around = GetPixel(screen, left - 1, middle_y) == ink ||
                 GetPixel(screen, right, middle_y) == ink ||
                 GetPixel(screen, middle_x, top - 1) == ink ||
                 GetPixel(screen, middle_x, bottom) == ink;

    (void) ReleaseDC(0, screen);

    return there && !around;
}

static int box_is(void *dc, int left, int top, int right, int bottom)
{
    RECT box = {0, 0, 0, 0};

    return GetClipBox(dc, &box) == SIMPLEREGION && box.left == left && box.top == top &&
           box.right == right && box.bottom == bottom;
}

/* The DC of a window not shown yet, which is moved and shown: a Visual Basic form's. */
static int before_shown(void)
{
    void *hwnd = window_at(WS_POPUP, 0, 13, 200, 100, 0);
    void *dc = GetDC(hwnd);
    int right;

    move(hwnd, 300, 200);
    (void) ShowWindow(hwnd, SW_SHOWNA);
    (void) UpdateWindow(hwnd);
    right = box_is(dc, 0, 0, 200, 100);
    fill(dc);
    right = shows(300, 200, 500, 300) && right;
    (void) ReleaseDC(hwnd, dc);
    (void) DestroyWindow(hwnd);

    return right;
}

/* The program's clip region is kept from (0, 0), and goes along. */
static int moved(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 200, 100, 0);
    void *dc = GetDC(hwnd);
    void *region = CreateRectRgn(10, 10, 60, 40);
    int right;

    move(hwnd, 300, 200);
    (void) UpdateWindow(hwnd);
    fill(dc);
    right = shows(300, 200, 500, 300);
    (void) SelectClipRgn(dc, region);
    move(hwnd, 120, 90);
    (void) UpdateWindow(hwnd);
    right = box_is(dc, 10, 10, 60, 40) && right;
    fill(dc);
    right = shows(130, 100, 180, 130) && right;
    (void) DeleteObject(region);
    (void) ReleaseDC(hwnd, dc);
    (void) DestroyWindow(hwnd);

    return right;
}

static int sized(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 100, 60, 0);
    void *dc = GetDC(hwnd);
    int right;

    size(hwnd, 200, 120);
    (void) UpdateWindow(hwnd);
    right = box_is(dc, 0, 0, 200, 120);
    fill(dc);
    right = shows(100, 60, 300, 180) && right;
    size(hwnd, 50, 30);
    (void) UpdateWindow(hwnd);
    right = box_is(dc, 0, 0, 50, 30) && right;
    fill(dc);
    right = shows(100, 60, 150, 90) && right;
    (void) ReleaseDC(hwnd, dc);
    (void) DestroyWindow(hwnd);

    return right;
}

/* A caption put on the window: its client begins lower and is smaller, and its own corner stays. */
static int framed(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 200, 100, 0);
    void *client = GetDC(hwnd);
    void *whole = GetWindowDC(hwnd);
    int right;

    (void) SetWindowLongA(hwnd, GWL_STYLE, (long) (WS_POPUP | WS_VISIBLE | WS_CAPTION));
    (void) SetWindowPos(hwnd, 0, 0, 0, 0, 0,
                        SWP_NOSIZE | SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE | SWP_FRAMECHANGED);
    (void) UpdateWindow(hwnd);
    right = box_is(client, 0, 0, 194, 75) && box_is(whole, 0, 0, 200, 100);
    fill(client);
    right = shows(103, 82, 297, 157) && right;
    move(hwnd, 300, 200);
    (void) UpdateWindow(hwnd);
    fill(whole);
    right = shows(300, 200, 500, 300) && right;
    (void) ReleaseDC(hwnd, client);
    (void) ReleaseDC(hwnd, whole);
    (void) DestroyWindow(hwnd);

    return right;
}

static int parent_moved(void)
{
    void *parent = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 300, 200, 0);
    void *child = window_at(WS_CHILD | WS_VISIBLE, 20, 20, 100, 50, parent);
    void *dc = GetDC(child);
    void *wide = GetDCEx(child, 0, DCX_CACHE | DCX_PARENTCLIP);
    int right;

    move(parent, 200, 150);
    (void) UpdateWindow(parent);
    (void) UpdateWindow(child);
    right = box_is(dc, 0, 0, 100, 50) && box_is(wide, -20, -20, 280, 180);
    fill(wide);
    right = shows(200, 150, 500, 350) && right;
    fill(dc);
    right = shows(220, 170, 320, 220) && right;
    (void) ReleaseDC(child, dc);
    (void) ReleaseDC(child, wide);
    (void) DestroyWindow(parent);

    return right;
}

static int given(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 200, 100, 0);
    void *dc = GetDCEx(hwnd, CreateRectRgn(110, 70, 160, 100), DCX_CACHE | DCX_INTERSECTRGN);
    int right = box_is(dc, 10, 10, 60, 40);

    move(hwnd, 108, 65);
    (void) UpdateWindow(hwnd);
    right = box_is(dc, 2, 5, 52, 35) && right;
    fill(dc);
    right = shows(110, 70, 160, 100) && right;
    (void) ReleaseDC(hwnd, dc);
    (void) DestroyWindow(hwnd);

    return right;
}

/* The region left out stays where it is; all the rest of the window is drawn, where it is now. */
static int left_out(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 200, 100, 0);
    void *dc = GetDCEx(hwnd, CreateRectRgn(110, 70, 160, 100), DCX_CACHE | DCX_EXCLUDERGN);
    void *screen;
    int right;

    move(hwnd, 108, 65);
    (void) UpdateWindow(hwnd);
    fill(dc);
    right = shows(108, 65, 308, 165);
    screen = GetDC(0);
    right = GetPixel(screen, 110, 70) != ink && GetPixel(screen, 159, 99) != ink &&
            GetPixel(screen, 109, 70) == ink && GetPixel(screen, 160, 99) == ink && right;
    (void) ReleaseDC(0, screen);
    (void) ReleaseDC(hwnd, dc);
    (void) DestroyWindow(hwnd);

    return right;
}

static int moves_at_paint;
static int painted;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    PAINTSTRUCT paint;
    void *dc;

    if (message != WM_PAINT) {
        return DefWindowProcA(hwnd, message, wParam, lParam);
    }

    dc = BeginPaint(hwnd, &paint);
    if (moves_at_paint) {
        moves_at_paint = 0;
        move(hwnd, 100, 52);
        painted = box_is(dc, 10, 18, 60, 48);
        fill(dc);
        painted = shows(110, 70, 160, 100) && painted;
    }
    (void) EndPaint(hwnd, &paint);

    return 0;
}

static int paint_moved(void)
{
    void *hwnd = window_at(WS_POPUP | WS_VISIBLE, 100, 60, 200, 100, 0);
    RECT owed = {10, 10, 60, 40};

    (void) UpdateWindow(hwnd);
    moves_at_paint = 1;
    (void) InvalidateRect(hwnd, &owed, 0);
    (void) UpdateWindow(hwnd);
    (void) DestroyWindow(hwnd);

    return painted;
}

void __stdcall mainCRTStartup(void)
{
    WNDCLASSA wc = {0};
    unsigned int status = 0;

    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = CLASS;
    (void) RegisterClassA(&wc);

    if (before_shown()) {
        status |= APP_GUI_HELD_DC_BEFORE_SHOWN;
    }
    if (moved()) {
        status |= APP_GUI_HELD_DC_MOVED;
    }
    if (sized()) {
        status |= APP_GUI_HELD_DC_SIZED;
    }
    if (framed()) {
        status |= APP_GUI_HELD_DC_FRAMED;
    }
    if (parent_moved()) {
        status |= APP_GUI_HELD_DC_PARENT_MOVED;
    }
    if (given()) {
        status |= APP_GUI_HELD_DC_GIVEN;
    }
    if (paint_moved()) {
        status |= APP_GUI_HELD_DC_PAINT_MOVED;
    }
    if (left_out()) {
        status |= APP_GUI_HELD_DC_LEFT_OUT;
    }

    ExitProcess(APP_CHECKS_STATUS(status));
}
