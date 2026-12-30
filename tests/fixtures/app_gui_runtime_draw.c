/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's drawing calls that Visual Basic's runtimes import, in a memory DC:
 * SetPixelV inside the bitmap, outside it, outside the clip and with no DC;
 * regions made of data, as they are and through a transform; and paths: what
 * they take and what they leave out, in what order their calls work, and
 * what is made of them. One is left open for the program's end.
 * It reports in its exit status (ADR-029).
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
    unsigned long dwSize;
    unsigned long iType;
    unsigned long nCount;
    unsigned long nRgnSize;
    RECT rcBound;
    RECT rects[3];
} REGIONDATA;

/* A transform's six floats, as their bits. */
typedef struct
{
    unsigned long eM11;
    unsigned long eM12;
    unsigned long eM21;
    unsigned long eM22;
    unsigned long eDx;
    unsigned long eDy;
} XFORMBITS;

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateBitmap(int nWidth, int nHeight, unsigned int nPlanes,
                                                   unsigned int nBitCount, const void *lpBits);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall SetPixelV(void *hdc, int X, int Y, unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                    int nBottomRect);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, void *lpPoint);

__declspec(dllimport) void *__stdcall ExtCreateRegion(const void *lpXform, unsigned long nCount,
                                                      const void *lpRgnData);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);
__declspec(dllimport) int __stdcall PtInRegion(void *hrgn, int X, int Y);

__declspec(dllimport) int __stdcall BeginPath(void *hdc);
__declspec(dllimport) int __stdcall EndPath(void *hdc);
__declspec(dllimport) void *__stdcall PathToRegion(void *hdc);
__declspec(dllimport) int __stdcall WidenPath(void *hdc);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) int __stdcall SelectClipPath(void *hdc, int iMode);
__declspec(dllimport) void *__stdcall CreatePolygonRgn(const POINT *lppt, int cPoints,
                                                       int fnPolyFillMode);
__declspec(dllimport) int __stdcall EqualRgn(void *hSrcRgn1, void *hSrcRgn2);
__declspec(dllimport) int __stdcall GetClipBox(void *hdc, RECT *lprc);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall Polyline(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall PolylineTo(void *hdc, const POINT *lppt,
                                               unsigned long cCount);
__declspec(dllimport) int __stdcall PolyPolygon(void *hdc, const POINT *lpPoints,
                                                const int *lpPolyCounts, int nCount);
__declspec(dllimport) int __stdcall PolyBezierTo(void *hdc, const POINT *lppt,
                                                 unsigned long cCount);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall Ellipse(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                            int nBottomRect);
__declspec(dllimport) int __stdcall RoundRect(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect, int nWidth,
                                              int nHeight);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall SetPolyFillMode(void *hdc, int iPolyFillMode);

#define MARK 0x5A5A5A5AUL
#define WHITENESS 0x00FF0062UL
#define WHITE 0x00FFFFFFUL
#define RED 0x000000FFUL
#define SIDE 40

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int pixel(void *dc, int x, int y)
{
    int answer;

    SetLastError(MARK);
    CALL(answer = SetPixelV(dc, x, y, RED));

    return GetLastError() == MARK ? answer : -1;
}

static int pixels_right(void *dc)
{
    void *clip = CreateRectRgn(0, 0, 10, 10);
    int inside = pixel(dc, 3, 4) == 1 && GetPixel(dc, 3, 4) == RED && pixel(dc, 39, 39) == 1;
    int outside = pixel(dc, -1, 4) == 0 && pixel(dc, SIDE, 4) == 0 && pixel(dc, 4, SIDE) == 0 &&
                  pixel(0, 1, 1) == 0;
    int clipped;
    int moved;

    SelectClipRgn(dc, clip);
    clipped = pixel(dc, 20, 20) == 0 && pixel(dc, 9, 9) == 1;
    SelectClipRgn(dc, 0);
    DeleteObject(clip);
    clipped = clipped && GetPixel(dc, 20, 20) == WHITE;

    SetViewportOrgEx(dc, 5, 5, 0);
    moved = pixel(dc, 25, 26) == 1;
    SetViewportOrgEx(dc, 0, 0, 0);

    return inside && outside && clipped && moved && GetPixel(dc, 30, 31) == RED;
}

#define FLOAT_HALF 0x3F000000UL
#define FLOAT_1 0x3F800000UL
#define FLOAT_2 0x40000000UL
#define FLOAT_MINUS_1 0xBF800000UL
#define FLOAT_MINUS_3 0xC0400000UL

/* The region's kind when its box is this one, or 0; it is deleted. */
static int region_is(void *region, long left, long top, long right, long bottom)
{
    RECT box = {-1, -1, -1, -1};
    int kind = region != 0 ? GetRgnBox(region, &box) : 0;

    if (region != 0) {
        DeleteObject(region);
    }

    return box.left == left && box.top == top && box.right == right && box.bottom == bottom ? kind
                                                                                            : 0;
}

static int regions_right(void)
{
    static REGIONDATA data = {32, 1, 3, 48, {1, 2, 60, 70},
                              {{1, 2, 11, 12}, {21, 2, 31, 12}, {5, 30, 60, 70}}};
    XFORMBITS transform = {FLOAT_2, 0, 0, FLOAT_1, 0, FLOAT_1};
    void *region;
    int plain;
    int sizes;
    int scaled;
    int leaning;
    int refused;

    SetLastError(MARK);
    CALL(region = ExtCreateRegion(0, 80, &data));
    plain = PtInRegion(region, 25, 5) && !PtInRegion(region, 15, 5) && PtInRegion(region, 5, 30) &&
            region_is(region, 1, 2, 60, 70) == 3;

    /* What the sizes say counts for nothing. */
    data.dwSize = 28;
    data.nRgnSize = 0;
    data.nCount = 1;
    sizes = region_is(ExtCreateRegion(0, 0, &data), 1, 2, 11, 12) == 2;
    data.nCount = 0;
    sizes = sizes && region_is(ExtCreateRegion(0, 32, &data), 0, 0, 0, 0) == 1;

    data.nCount = 3;
    scaled = region_is(ExtCreateRegion(&transform, 80, &data), 2, 3, 120, 71) == 3;
    transform.eM11 = FLOAT_HALF;
    transform.eDx = FLOAT_MINUS_3;
    scaled = scaled && region_is(ExtCreateRegion(&transform, 80, &data), -2, 3, 27, 71) == 3;
    transform.eM11 = FLOAT_MINUS_1;
    scaled = scaled && region_is(ExtCreateRegion(&transform, 80, &data), 0, 0, 0, 0) == 1;

    /* A square leant to the right by as much as it is high. */
    transform.eM11 = FLOAT_1;
    transform.eM21 = FLOAT_1;
    transform.eDx = 0;
    transform.eDy = 0;
    data.nCount = 1;
    region = ExtCreateRegion(&transform, 80, &data);
    leaning = region != 0 && PtInRegion(region, 5, 3) && !PtInRegion(region, 20, 3) &&
              PtInRegion(region, 20, 11) && !PtInRegion(region, 5, 11);
    DeleteObject(region);

    data.iType = 2;
    refused = ExtCreateRegion(0, 80, &data) == 0 && ExtCreateRegion(0, 32, 0) == 0;

    return plain && sizes && scaled && leaning && refused && GetLastError() == MARK;
}

#define ALTERNATE 1
#define WINDING 2
#define RGN_AND 1
#define RGN_COPY 5
#define NULLREGION 1

static const POINT triangle[4] = {{4, 4}, {34, 9}, {12, 33}, {4, 4}};

/* Whether the path, ended, fills what a polygon does; both are gone then. */
static int fills(void *dc, const POINT *points, int count)
{
    void *polygon = CreatePolygonRgn(points, count, ALTERNATE);
    int ended = EndPath(dc);
    void *region = PathToRegion(dc);
    int same = ended && region != 0 && EqualRgn(region, polygon) == 1;

    DeleteObject(polygon);
    DeleteObject(region);

    return same;
}

static int blank(void *dc)
{
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            if (GetPixel(dc, x, y) != WHITE) {
                return 0;
            }
        }
    }

    return 1;
}

static int order_right(void *dc)
{
    int right;
    void *region;

    SetLastError(MARK);
    right = EndPath(dc) == 0 && PathToRegion(dc) == 0 && SelectClipPath(dc, RGN_COPY) == 0;
    CALL(right = right && BeginPath(dc) == 1);
    Polygon(dc, triangle, 3);
    /* Begun again, it is empty; and open, it makes no region and stays. */
    right = right && BeginPath(dc) == 1 && PathToRegion(dc) == 0;
    CALL(right = right && EndPath(dc) == 1 && EndPath(dc) == 0);
    CALL(region = PathToRegion(dc));
    right = right && region == 0 && BeginPath(0) == 0 && EndPath(0) == 0 && PathToRegion(0) == 0;

    return right && GetLastError() == MARK;
}

static int figures_right(void *dc)
{
    static const POINT holed[8] = {{2, 2}, {30, 2}, {30, 30}, {2, 30},
                                   {8, 8}, {20, 8}, {20, 20}, {8, 20}};
    static const int counts[2] = {4, 4};
    POINT position;
    void *region;
    int right;

    BeginPath(dc);
    MoveToEx(dc, 4, 4, 0);
    right = LineTo(dc, 34, 9) && LineTo(dc, 12, 33);
    MoveToEx(dc, 0, 0, &position);
    right = right && position.x == 12 && position.y == 33 && fills(dc, triangle, 3);

    BeginPath(dc);
    right = right && Polygon(dc, triangle, 3) && fills(dc, triangle, 3);
    BeginPath(dc);
    right = right && Polyline(dc, triangle, 3) && fills(dc, triangle, 3);
    BeginPath(dc);
    MoveToEx(dc, 4, 4, 0);
    right = right && PolylineTo(dc, triangle + 1, 2) && fills(dc, triangle, 3);

    /* A line that goes on after the position moved is a figure of its own. */
    BeginPath(dc);
    MoveToEx(dc, 2, 2, 0);
    PolylineTo(dc, holed + 1, 3);
    MoveToEx(dc, 8, 8, 0);
    LineTo(dc, 20, 8);
    LineTo(dc, 20, 20);
    LineTo(dc, 8, 20);
    EndPath(dc);
    region = PathToRegion(dc);
    right = right && PtInRegion(region, 4, 4) && !PtInRegion(region, 10, 10) &&
            PtInRegion(region, 25, 25) && !PtInRegion(region, 31, 5);
    DeleteObject(region);

    /* By the fill mode, which alone fills the hole. */
    SetPolyFillMode(dc, WINDING);
    BeginPath(dc);
    right = right && PolyPolygon(dc, holed, counts, 2);
    EndPath(dc);
    region = PathToRegion(dc);
    right = right && PtInRegion(region, 4, 4) && PtInRegion(region, 10, 10);
    DeleteObject(region);
    SetPolyFillMode(dc, ALTERNATE);

    BeginPath(dc);
    MoveToEx(dc, 4, 30, 0);
    right = right && PolyBezierTo(dc, holed, 3);
    EndPath(dc);
    region = PathToRegion(dc);
    right = right && region != 0;
    DeleteObject(region);

    return right && blank(dc);
}

static int left_out(void *dc)
{
    int right;
    void *region;

    BeginPath(dc);
    right = Rectangle(dc, 4, 4, 30, 30) && Ellipse(dc, 4, 4, 30, 30) &&
            RoundRect(dc, 4, 4, 30, 30, 5, 5);
    EndPath(dc);
    right = right && PathToRegion(dc) == 0 && blank(dc);

    /* A line alone fills nothing, and that is a region. */
    BeginPath(dc);
    MoveToEx(dc, 6, 20, 0);
    LineTo(dc, 30, 20);
    EndPath(dc);
    region = PathToRegion(dc);

    return right && region_is(region, 0, 0, 0, 0) == NULLREGION && blank(dc);
}

/* More points than its first block of memory holds, and more than a polygon may have. */
static int grown_right(void *dc)
{
    void *region;
    int right;

    BeginPath(dc);
    MoveToEx(dc, 0, 0, 0);
    for (int index = 1; index <= 900; index++) {
        LineTo(dc, index, index % 2 != 0 ? 0 : 1);
    }
    LineTo(dc, 900, 50);
    LineTo(dc, 0, 50);
    EndPath(dc);
    region = PathToRegion(dc);
    right = region != 0 && PtInRegion(region, 2, 20) && PtInRegion(region, 898, 20) &&
            !PtInRegion(region, 2, 51);
    DeleteObject(region);

    BeginPath(dc);
    MoveToEx(dc, 0, 0, 0);
    for (int index = 1; index <= 3000; index++) {
        LineTo(dc, index, index % 2 != 0 ? 0 : 1);
    }
    EndPath(dc);

    return right && PathToRegion(dc) == 0;
}

static int clipped_right(void *dc)
{
    RECT box;
    int right;

    BeginPath(dc);
    Polygon(dc, triangle, 3);
    right = SelectClipPath(dc, RGN_COPY) == 0;
    EndPath(dc);
    right = right && SelectClipPath(dc, RGN_COPY) == 1 && SelectClipPath(dc, RGN_COPY) == 0 &&
            GetClipBox(dc, &box) != NULLREGION && box.right <= SIDE && pixel(dc, 1, 1) == 0 &&
            pixel(dc, 15, 15) == 1;

    /* And with a line, nothing (Q100GCLP pline). */
    BeginPath(dc);
    MoveToEx(dc, 4, 4, 0);
    LineTo(dc, 28, 20);
    EndPath(dc);
    right = right && SelectClipPath(dc, RGN_AND) == 1 && GetClipBox(dc, &box) == NULLREGION;
    SelectClipRgn(dc, 0);

    return right;
}

/* A line of the path widened by the DC's pen, whose region is its answer. */
static void *widened(void *dc, int width, int answer)
{
    void *pen = CreatePen(0, width, 0);
    void *old = SelectObject(dc, pen);
    int right;

    BeginPath(dc);
    MoveToEx(dc, 6, 20, 0);
    LineTo(dc, 30, 20);
    right = WidenPath(dc) == 0;
    EndPath(dc);
    right = right && WidenPath(dc) == answer;
    SelectObject(dc, old);
    DeleteObject(pen);

    void *region = PathToRegion(dc);

    if (!right) {
        DeleteObject(region);
        region = 0;
    }

    return region;
}

static int widened_right(void *dc)
{
    int right = WidenPath(dc) == 0 && WidenPath(0) == 0;

    /* What SelectClipPath's test drew. */
    PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS);

    /* No pen makes anything of an empty path, which is no failure (Q119PTH wide0). */
    BeginPath(dc);
    EndPath(dc);
    right = right && WidenPath(dc) == 1 && PathToRegion(dc) == 0;

    /* A pen of width 0 leaves the line, which fills nothing. */
    right = right && region_is(widened(dc, 0, 0), 0, 0, 0, 0) == NULLREGION;
    right = right && region_is(widened(dc, 1, 1), 6, 20, 30, 21) != 0;
    right = right && region_is(widened(dc, 5, 1), 4, 18, 32, 23) != 0;

    /* More of it than the first block holds. */
    BeginPath(dc);
    MoveToEx(dc, 0, 0, 0);
    for (int index = 1; index <= 200; index++) {
        LineTo(dc, index * 2, index % 2 != 0 ? 1 : 0);
    }
    EndPath(dc);

    /* The stock pen has width 0. */
    right = right && WidenPath(dc) == 0;

    void *pen = CreatePen(0, 1, 0);
    void *old = SelectObject(dc, pen);

    right = right && WidenPath(dc) == 1;
    SelectObject(dc, old);
    DeleteObject(pen);

    void *region = PathToRegion(dc);

    return right && region_is(region, 0, 0, 400, 2) != 0 && blank(dc);
}

/* A path outlives a RestoreDC, and drawing goes on once it ended. */
static int kept_right(void *dc)
{
    int right;

    SaveDC(dc);
    BeginPath(dc);
    SaveDC(dc);
    Polygon(dc, triangle, 3);
    RestoreDC(dc, 1);
    right = fills(dc, triangle, 3) && GetPixel(dc, 4, 6) != 0;

    BeginPath(dc);
    EndPath(dc);
    MoveToEx(dc, 2, 38, 0);
    LineTo(dc, 20, 38);

    return right && GetPixel(dc, 5, 38) == 0;
}

void mainCRTStartup(void)
{
    void *dc = CreateCompatibleDC(0);
    void *bitmap = CreateBitmap(SIDE, SIDE, 1, 32, 0);
    void *old = SelectObject(dc, bitmap);
    unsigned long checks = 0;

    PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS);
    checks |= pixels_right(dc) ? APP_GUI_RUNTIME_DRAW_PIXEL : 0;
    checks |= regions_right() ? APP_GUI_RUNTIME_DRAW_REGION : 0;
    PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS);
    checks |= order_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_ORDER : 0;
    checks |= figures_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_FIGURES : 0;
    checks |= left_out(dc) ? APP_GUI_RUNTIME_DRAW_PATH_LEFT_OUT : 0;
    checks |= grown_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_GROWN : 0;
    checks |= clipped_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_CLIP : 0;
    checks |= widened_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_WIDENED : 0;
    checks |= kept_right(dc) ? APP_GUI_RUNTIME_DRAW_PATH_KEPT : 0;
    checks |= stack_balanced ? APP_GUI_RUNTIME_DRAW_STACK_BALANCE : 0;
    BeginPath(dc);
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);
    BeginPath(CreateCompatibleDC(0));

    ExitProcess(APP_CHECKS_STATUS(checks));
}
