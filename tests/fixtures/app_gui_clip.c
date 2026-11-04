/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Clip regions as a program uses them, held to what Windows 95 answered in
 * Q36RGN's clip and savedc phases, in a 32x32 memory DC as the probe used:
 * none, one selected and copied, cut by rectangles, moved, tested for
 * points and rectangles, and taken away again; the clip kept in device
 * units through a window origin, SaveDC and RestoreDC; an ellipse drawn
 * through; and a window DC with another window over it. A clip is left in
 * a DC for the end of the process to give back. One bit per rule that held,
 * with the app_checks signature (ADR-029).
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
    unsigned long dwSize;
    unsigned long iType;
    unsigned long nCount;
    unsigned long nRgnSize;
    RECT rcBound;
} RGNDATAHEADER;

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_POPUP 0x80000000UL
#define WS_BORDER 0x00800000UL
#define WS_VISIBLE 0x10000000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define NULLREGION 1
#define SIMPLEREGION 2
#define COMPLEXREGION 3
#define BLACK_BRUSH 4
#define WHITENESS 0x00FF0062UL
#define CLR_INVALID 0xFFFFFFFFUL
#define RED 0x000000FFUL
#define BLACK 0x00000000UL
#define SIZE 32

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                   unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) void *__stdcall CreateEllipticRgn(int nLeftRect, int nTopRect,
                                                        int nRightRect, int nBottomRect);
__declspec(dllimport) unsigned long __stdcall GetRegionData(void *hRgn, unsigned long dwCount,
                                                            void *lpRgnData);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) int __stdcall GetClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) int __stdcall GetClipBox(void *hdc, RECT *lprc);
__declspec(dllimport) int __stdcall IntersectClipRect(void *hdc, int nLeftRect, int nTopRect,
                                                      int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall ExcludeClipRect(void *hdc, int nLeftRect, int nTopRect,
                                                    int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall OffsetClipRgn(void *hdc, int nXOffset, int nYOffset);
__declspec(dllimport) int __stdcall PtVisible(void *hdc, int X, int Y);
__declspec(dllimport) int __stdcall RectVisible(void *hdc, const RECT *lprc);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall SetWindowOrgEx(void *hdc, int X, int Y, void *lpPoint);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *dc;
static void *scratch;

static struct
{
    RGNDATAHEADER header;
    RECT rects[64];
} data;

static int same_rect(const RECT *rect, long left, long top, long right, long bottom)
{
    return rect->left == left && rect->top == top && rect->right == right &&
           rect->bottom == bottom;
}

/* GetClipBox's type and logical box. */
static int clip_is(void *hdc, int type, long left, long top, long right, long bottom)
{
    RECT box;
    int answer;

    CALL(answer = GetClipBox(hdc, &box));

    return answer == type && same_rect(&box, left, top, right, bottom);
}

/* The clip's rectangles through GetClipRgn into the scratch region; their count, or -1. */
static long clip_rects(void)
{
    unsigned long size;
    int has;

    CALL(has = GetClipRgn(dc, scratch));
    CALL(size = GetRegionData(scratch, sizeof(data), &data));

    return has == 1 && size != 0 ? (long) data.header.nCount : -1;
}

static void clear(void)
{
    CALL(SelectClipRgn(dc, 0));
    CALL(PatBlt(dc, 0, 0, SIZE, SIZE, WHITENESS));
}

/* Q36RGN clip none: the whole bitmap, and no clip region to copy. */
static unsigned long check_none(void)
{
    int has;

    clear();
    CALL(has = GetClipRgn(dc, scratch));

    return clip_is(dc, SIMPLEREGION, 0, 0, SIZE, SIZE) && has == 0 ? APP_GUI_CLIP_NONE : 0;
}

/*
 * Q36RGN clip select: a region selected is copied, so deleting it keeps the
 * clip; a fill lands only inside, and GetPixel outside answers CLR_INVALID.
 */
static unsigned long check_select(void)
{
    RECT whole = {0, 0, SIZE, SIZE};
    void *region;
    void *red;
    int answer;
    unsigned long inside;
    unsigned long outside;

    CALL(region = CreateRectRgn(4, 4, 20, 20));
    CALL(answer = SelectClipRgn(dc, region));
    CALL(DeleteObject(region));
    CALL(red = CreateSolidBrush(RED));
    CALL(FillRect(dc, &whole, red));
    CALL(inside = GetPixel(dc, 10, 10));
    CALL(outside = GetPixel(dc, 2, 2));
    CALL(DeleteObject(red));

    return answer == SIMPLEREGION && clip_is(dc, SIMPLEREGION, 4, 4, 20, 20) &&
                   clip_rects() == 1 && same_rect(&data.rects[0], 4, 4, 20, 20) &&
                   inside == RED && outside == CLR_INVALID
               ? APP_GUI_CLIP_SELECT
               : 0;
}

/* Q36RGN intersect, exclude, visible and offset, in the probe's order. */
static unsigned long check_cut(void)
{
    RECT hole = {10, 6, 14, 10};
    RECT edge = {9, 6, 14, 10};
    RECT out = {21, 21, 30, 30};
    int intersected;
    int excluded;
    int moved;
    int points;
    int in_hole;
    int at_edge;
    int outside;
    int held;

    CALL(intersected = IntersectClipRect(dc, 8, 0, 32, 12));
    held = intersected == SIMPLEREGION && clip_is(dc, SIMPLEREGION, 8, 4, 20, 12);
    CALL(excluded = ExcludeClipRect(dc, 10, 6, 14, 10));
    held = held && excluded == COMPLEXREGION && clip_rects() == 4 &&
           same_rect(&data.rects[0], 8, 4, 20, 6) && same_rect(&data.rects[1], 8, 6, 10, 10) &&
           same_rect(&data.rects[2], 14, 6, 20, 10) && same_rect(&data.rects[3], 8, 10, 20, 12);
    CALL(points = PtVisible(dc, 4, 4) || PtVisible(dc, 19, 19) || PtVisible(dc, 20, 20) ||
                  PtVisible(dc, 12, 8));
    CALL(in_hole = RectVisible(dc, &hole));
    CALL(at_edge = RectVisible(dc, &edge));
    CALL(outside = RectVisible(dc, &out));
    held = held && !points && in_hole == 0 && at_edge == 259 && outside == 0;
    CALL(moved = OffsetClipRgn(dc, 2, 2));
    held = held && moved == COMPLEXREGION && clip_is(dc, COMPLEXREGION, 10, 6, 22, 14);

    return held ? APP_GUI_CLIP_CUT : 0;
}

/* Q36RGN clip null: SelectClipRgn(NULL) gives the whole bitmap back. */
static unsigned long check_null(void)
{
    int answer;
    int has;

    CALL(answer = SelectClipRgn(dc, 0));
    CALL(has = GetClipRgn(dc, scratch));

    return answer == SIMPLEREGION && has == 0 && clip_is(dc, SIMPLEREGION, 0, 0, SIZE, SIZE)
               ? APP_GUI_CLIP_NULL
               : 0;
}

/*
 * Q36RGN savedc: the clip is kept in device units, so a window origin set
 * after it moves the logical box; a level cut further is undone by
 * RestoreDC.
 */
static unsigned long check_device(void)
{
    int held;

    clear();
    CALL(IntersectClipRect(dc, 2, 2, 20, 20));
    CALL(SetWindowOrgEx(dc, 3, 4, 0));
    held = clip_is(dc, SIMPLEREGION, 5, 6, 23, 24);
    CALL(SaveDC(dc));
    CALL(IntersectClipRect(dc, 5, 5, 10, 10));
    held = held && clip_is(dc, SIMPLEREGION, 5, 6, 10, 10);
    CALL(RestoreDC(dc, -1));
    held = held && clip_is(dc, SIMPLEREGION, 5, 6, 23, 24);
    CALL(SetWindowOrgEx(dc, 0, 0, 0));

    return held ? APP_GUI_CLIP_DEVICE : 0;
}

/*
 * An elliptic clip, selected through SelectObject, is drawn through whole:
 * the middle and the widest row's ends are filled, the corners cannot be
 * reached.
 */
static unsigned long check_ellipse(void)
{
    RECT whole = {0, 0, SIZE, SIZE};
    void *ellipse;
    void *answer;
    unsigned long middle;
    unsigned long left;
    unsigned long right;
    unsigned long corner;

    clear();
    CALL(ellipse = CreateEllipticRgn(0, 0, SIZE, SIZE));
    CALL(answer = SelectObject(dc, ellipse));
    CALL(FillRect(dc, &whole, GetStockObject(BLACK_BRUSH)));
    CALL(middle = GetPixel(dc, 16, 16));
    CALL(left = GetPixel(dc, 0, 15));
    CALL(right = GetPixel(dc, 30, 15));
    CALL(corner = GetPixel(dc, 1, 1));
    CALL(DeleteObject(ellipse));

    return (unsigned long) answer == COMPLEXREGION && middle == BLACK && left == BLACK &&
                   right == BLACK && corner == CLR_INVALID && clip_rects() > 4
               ? APP_GUI_CLIP_ELLIPSE
               : 0;
}

/*
 * Q36RGN wclip: a window DC with another window over part of it is complex,
 * its box the client; a rectangle under the other window cannot be seen.
 */
static unsigned long check_window(void)
{
    WNDCLASSA window_class;
    void *window;
    void *over;
    void *window_dc;
    RECT under = {250, 0, 280, 20};
    RECT clear_part = {0, 100, 20, 120};
    int hidden = -1;
    int seen = -1;
    int held = 0;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) DefWindowProcA;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_CLIP";
    CALL(RegisterClassA(&window_class));
    CALL(window = CreateWindowExA(0, "F95_CLIP", "clip", WS_OVERLAPPEDWINDOW, 40, 40, 300, 200, 0,
                                  0, GetModuleHandleA(0), 0));
    CALL(ShowWindow(window, SW_SHOW));
    CALL(over = CreateWindowExA(0, "F95_CLIP", "over", WS_POPUP | WS_BORDER | WS_VISIBLE, 280, 30,
                                120, 80, 0, 0, GetModuleHandleA(0), 0));
    CALL(window_dc = GetDC(window));
    if (window != 0 && over != 0 && window_dc != 0) {
        CALL(hidden = RectVisible(window_dc, &under));
        CALL(seen = RectVisible(window_dc, &clear_part));
        held = clip_is(window_dc, COMPLEXREGION, 0, 0, 292, 173) && hidden == 0 && seen == 259;
        CALL(ReleaseDC(window, window_dc));
    }
    CALL(DestroyWindow(over));
    CALL(DestroyWindow(window));

    return held ? APP_GUI_CLIP_WINDOW : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    void *screen;
    void *bitmap;
    void *kept;

    CALL(screen = GetDC(0));
    CALL(dc = CreateCompatibleDC(screen));
    CALL(bitmap = CreateCompatibleBitmap(screen, SIZE, SIZE));
    CALL(scratch = CreateRectRgn(0, 0, 0, 0));
    CALL(ReleaseDC(0, screen));
    if (dc != 0 && bitmap != 0 && scratch != 0) {
        CALL(SelectObject(dc, bitmap));
        bits |= check_none();
        bits |= check_select();
        bits |= check_cut();
        bits |= check_null();
        bits |= check_device();
        bits |= check_ellipse();
        bits |= check_window();
        /* A clip left in the DC, and the DC, for the end of the process to give back. */
        CALL(kept = CreateEllipticRgn(2, 2, 30, 30));
        CALL(SelectClipRgn(dc, kept));
        CALL(SaveDC(dc));
        CALL(DeleteObject(kept));
    }
    if (stack_balanced) {
        bits |= APP_GUI_CLIP_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
