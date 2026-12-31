/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The DC that a window of a CS_OWNDC class has for life, and the one that the
 * windows of a CS_CLASSDC class share, as Windows 95 has them: GetDC answers
 * the same one each time with all that was set in it, WM_ERASEBKGND brings it
 * and BeginPaint answers it, clipped to what is owed until EndPaint, and it
 * goes with its window. A DC asked for out of the cache is another one. It
 * reports through its exit status (ADR-029).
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
__declspec(dllimport) int __stdcall UnregisterClassA(const char *lpClassName, void *hInstance);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) int __stdcall InvalidateRect(void *hWnd, const RECT *lpRect, int bErase);
__declspec(dllimport) int __stdcall GetUpdateRect(void *hWnd, RECT *lpRect, int bErase);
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
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall SetMapMode(void *hdc, int fnMapMode);
__declspec(dllimport) int __stdcall SetWindowExtEx(void *hdc, int nXExtent, int nYExtent,
                                                   void *lpSize);
__declspec(dllimport) int __stdcall SetViewportExtEx(void *hdc, int nXExtent, int nYExtent,
                                                     void *lpSize);

#define WM_PAINT 0x000F
#define WM_ERASEBKGND 0x0014
#define WS_POPUP 0x80000000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define CS_OWNDC 0x0020
#define CS_CLASSDC 0x0040
#define DCX_WINDOW 0x0001UL
#define DCX_CACHE 0x0002UL
#define DCX_PARENTCLIP 0x0020UL
#define DCX_INTERSECTRGN 0x0080UL
#define MM_ANISOTROPIC 8

#define OWN "OwnDc"
#define SHARED "SharedDc"
#define FIRST_COLOUR 0x00123456UL
#define SECOND_COLOUR 0x00654321UL
#define FAR 400

static unsigned long ink = 0x0040A000UL;

static void *window_of(const char *class_name, int x)
{
    void *hwnd = CreateWindowExA(0, class_name, 0, WS_POPUP | WS_VISIBLE, x, 60, 200, 100, 0, 0,
                                 GetModuleHandleA(0), 0);

    (void) UpdateWindow(hwnd);

    return hwnd;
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

static int inked(int x, int y)
{
    void *screen = GetDC(0);
    int there = GetPixel(screen, x, y) == ink;

    (void) ReleaseDC(0, screen);

    return there;
}

/* Whether the last fill's colour is in the corners of this rectangle of the screen and not past them. */
static int shows(int left, int top, int right, int bottom)
{
    return inked(left, top) && inked(right - 1, bottom - 1) && !inked(left - 1, top) &&
           !inked(left, top - 1) && !inked(right, bottom - 1) && !inked(right - 1, bottom);
}

static int box_is(void *dc, int left, int top, int right, int bottom)
{
    RECT box = {0, 0, 0, 0};

    return GetClipBox(dc, &box) != 0 && box.left == left && box.top == top && box.right == right &&
           box.bottom == bottom;
}

static int rect_is(const RECT *rect, int left, int top, int right, int bottom)
{
    return rect->left == left && rect->top == top && rect->right == right && rect->bottom == bottom;
}

/* The same DC each time, with its state; ReleaseDC takes nothing back and says it did. */
static int kept(void)
{
    void *hwnd = window_of(OWN, 100);
    void *other = window_of(OWN, 320);
    void *dc = GetDC(hwnd);
    void *second = GetDC(other);
    int right = dc != 0 && GetDC(hwnd) == dc && second != dc;

    (void) SetTextColor(dc, FIRST_COLOUR);
    right = ReleaseDC(hwnd, dc) == 1 && ReleaseDC(hwnd, dc) == 1 && right;
    right = GetDC(hwnd) == dc && GetTextColor(dc) == FIRST_COLOUR && GetTextColor(second) == 0 &&
            right;
    right = GetDCEx(hwnd, 0, 0) == dc && right;
    (void) ReleaseDC(hwnd, dc);
    fill(dc);
    right = shows(100, 60, 300, 160) && right;
    (void) DestroyWindow(other);
    (void) DestroyWindow(hwnd);

    return right;
}

/* A DC out of the cache, or of the whole window, is a new one, and goes when it is given back. */
static int others(void)
{
    void *hwnd = window_of(OWN, 100);
    void *dc = GetDC(hwnd);
    void *cached = GetDCEx(hwnd, 0, DCX_CACHE);
    void *whole = GetWindowDC(hwnd);
    int right;

    (void) SetTextColor(dc, FIRST_COLOUR);
    right = cached != 0 && whole != 0 && cached != dc && whole != dc && GetTextColor(cached) == 0 &&
            GetTextColor(whole) == 0;
    right = ReleaseDC(hwnd, cached) == 1 && ReleaseDC(hwnd, whole) == 1 && right;
    right = GetTextColor(dc) == FIRST_COLOUR && right;
    (void) DestroyWindow(hwnd);

    return right;
}

/* It is gone with its window. */
static int gone(void)
{
    void *hwnd = window_of(OWN, 100);
    void *dc = GetDC(hwnd);
    RECT box;

    (void) DestroyWindow(hwnd);

    return dc != 0 && GetClipBox(dc, &box) == 0 && ReleaseDC(0, dc) == 0;
}

typedef enum
{
    PaintNothing,
    PaintClipped,
    PaintRestored,
    PaintScaled
} Painting;

static Painting painting;
static void *held;
static int erased;
static int painted;

static long __stdcall procedure(void *hwnd, unsigned int message, unsigned int wParam, long lParam)
{
    PAINTSTRUCT paint;
    void *dc;

    if (message == WM_ERASEBKGND && painting == PaintClipped) {
        erased = (void *) wParam == held && GetTextColor(held) == FIRST_COLOUR &&
                 box_is(held, 10, 10, 60, 40);
        return 1;
    }
    if (message != WM_PAINT) {
        return DefWindowProcA(hwnd, message, wParam, lParam);
    }

    dc = BeginPaint(hwnd, &paint);
    if (painting == PaintClipped) {
        painted = dc == held && GetTextColor(dc) == FIRST_COLOUR && GetDC(hwnd) == held &&
                  ReleaseDC(hwnd, held) == 1 && box_is(held, 10, 10, 60, 40) &&
                  rect_is(&paint.rcPaint, 10, 10, 60, 40);
        fill(held);
        painted = shows(110, 70, 160, 100) && painted;
        (void) SetTextColor(dc, SECOND_COLOUR);
    } else if (painting == PaintRestored) {
        painted = RestoreDC(dc, -1) != 0 && GetTextColor(dc) == FIRST_COLOUR &&
                  box_is(dc, 10, 10, 60, 40);
    } else if (painting == PaintScaled) {
        painted = box_is(dc, 5, 5, 30, 20) && rect_is(&paint.rcPaint, 5, 5, 30, 20);
        fill(dc);
        painted = shows(110, 70, 160, 100) && painted;
    }
    painting = PaintNothing;
    (void) EndPaint(hwnd, &paint);

    return 0;
}

static void paint_part(void *hwnd, Painting what)
{
    RECT owed = {10, 10, 60, 40};

    painted = 0;
    painting = what;
    (void) InvalidateRect(hwnd, &owed, 1);
    (void) UpdateWindow(hwnd);
}

/* It paints: clipped to what is owed, through whatever handle it is held by, until EndPaint. */
static int paints(void)
{
    void *hwnd = window_of(OWN, 100);
    void *region = CreateRectRgn(20, 20, 90, 30);
    int right;

    held = GetDC(hwnd);
    (void) SetTextColor(held, FIRST_COLOUR);
    paint_part(hwnd, PaintClipped);
    right = erased && painted && GetTextColor(held) == SECOND_COLOUR &&
            box_is(held, 0, 0, 200, 100);
    fill(held);
    right = shows(100, 60, 300, 160) && right;

    /* The program's own clip region stays in it, painting or not. */
    (void) SelectClipRgn(held, region);
    (void) SetTextColor(held, FIRST_COLOUR);
    (void) SaveDC(held);
    (void) SetTextColor(held, SECOND_COLOUR);
    (void) SelectClipRgn(held, 0);
    paint_part(hwnd, PaintNothing);
    right = box_is(held, 0, 0, 200, 100) && right;
    (void) RestoreDC(held, -1);
    right = box_is(held, 20, 20, 90, 30) && GetTextColor(held) == FIRST_COLOUR && right;
    (void) DeleteObject(region);
    (void) DestroyWindow(hwnd);

    return right;
}

/* A state brought back while it paints, one kept before, lets it draw on no more of the window. */
static int restores(void)
{
    void *hwnd = window_of(OWN, 100);
    int right;

    held = GetDC(hwnd);
    (void) SetTextColor(held, FIRST_COLOUR);
    (void) SaveDC(held);
    (void) SetTextColor(held, SECOND_COLOUR);
    paint_part(hwnd, PaintRestored);
    right = painted && box_is(held, 0, 0, 200, 100);
    (void) DestroyWindow(hwnd);

    return right;
}

/* With a scale of the program's, what is owed is told in its units. */
static int scales(void)
{
    void *hwnd = window_of(OWN, 100);
    RECT owed = {10, 10, 60, 40};
    RECT told = {0, 0, 0, 0};
    int right;

    held = GetDC(hwnd);
    (void) SetMapMode(held, MM_ANISOTROPIC);
    (void) SetWindowExtEx(held, 100, 100, 0);
    (void) SetViewportExtEx(held, 200, 200, 0);
    (void) InvalidateRect(hwnd, &owed, 0);
    right = GetUpdateRect(hwnd, &told, 0) != 0 && rect_is(&told, 5, 5, 30, 20);
    paint_part(hwnd, PaintScaled);
    right = painted && right;
    (void) DestroyWindow(hwnd);

    return right;
}

/* One DC for all windows of the class: it is the window's that asked for it last. */
static int shared(void)
{
    void *hwnd = window_of(SHARED, 100);
    void *other = window_of(SHARED, 320);
    void *dc = GetDC(hwnd);
    RECT box;
    int right;

    (void) SetTextColor(dc, FIRST_COLOUR);
    right = dc != 0 && GetDC(other) == dc && GetTextColor(dc) == FIRST_COLOUR;
    fill(dc);
    right = shows(320, 60, 520, 160) && right;
    right = GetDC(hwnd) == dc && right;
    fill(dc);
    right = shows(100, 60, 300, 160) && right;
    (void) DestroyWindow(hwnd);
    right = GetDC(other) == dc && GetTextColor(dc) == FIRST_COLOUR && right;
    (void) DestroyWindow(other);
    right = GetClipBox(dc, &box) != 0 && right;
    right = UnregisterClassA(SHARED, GetModuleHandleA(0)) != 0 && right;
    right = GetClipBox(dc, &box) == 0 && right;

    return right;
}

/* GetDCEx's flags: DCX_PARENTCLIP brings another DC, and a region stays in the window's own. */
static int flags(void)
{
    void *parent = window_of(OWN, 100);
    void *child = CreateWindowExA(0, OWN, 0, WS_CHILD | WS_VISIBLE, 20, 10, 80, 50, parent, 0,
                                  GetModuleHandleA(0), 0);
    void *dc = GetDC(child);
    void *wide = GetDCEx(child, 0, DCX_PARENTCLIP);
    int right;

    (void) UpdateWindow(child);
    right = wide != 0 && wide != dc && box_is(wide, -20, -10, 180, 90) &&
            GetDCEx(child, 0, DCX_WINDOW) == dc && box_is(dc, 0, 0, 80, 50);
    (void) ReleaseDC(child, wide);
    right = GetDCEx(child, CreateRectRgn(130, 80, 150, 100), DCX_INTERSECTRGN) == dc && right;
    (void) ReleaseDC(child, dc);
    right = GetDC(child) == dc && box_is(dc, 10, 10, 30, 30) && right;
    fill(dc);
    right = shows(130, 80, 150, 100) && right;
    (void) DestroyWindow(parent);

    return right;
}

static void name_class(const char *name, unsigned int style)
{
    WNDCLASSA wc = {0};

    wc.style = style;
    wc.lpfnWndProc = procedure;
    wc.hInstance = GetModuleHandleA(0);
    wc.lpszClassName = name;
    (void) RegisterClassA(&wc);
}

void __stdcall mainCRTStartup(void)
{
    unsigned int status = 0;

    name_class(OWN, CS_OWNDC);
    name_class(SHARED, CS_CLASSDC);

    if (kept()) {
        status |= APP_GUI_OWN_DC_KEPT;
    }
    if (others()) {
        status |= APP_GUI_OWN_DC_OTHERS;
    }
    if (gone()) {
        status |= APP_GUI_OWN_DC_GONE;
    }
    if (paints()) {
        status |= APP_GUI_OWN_DC_PAINTS;
    }
    if (restores()) {
        status |= APP_GUI_OWN_DC_RESTORES;
    }
    if (scales()) {
        status |= APP_GUI_OWN_DC_SCALES;
    }
    if (shared()) {
        status |= APP_GUI_OWN_DC_SHARED;
    }
    if (flags()) {
        status |= APP_GUI_OWN_DC_FLAGS;
    }

    ExitProcess(APP_CHECKS_STATUS(status));
}
