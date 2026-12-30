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
 * and regions made of data, as they are and through a transform.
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

void mainCRTStartup(void)
{
    void *dc = CreateCompatibleDC(0);
    void *bitmap = CreateBitmap(SIDE, SIDE, 1, 32, 0);
    void *old = SelectObject(dc, bitmap);
    unsigned long checks = 0;

    PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS);
    checks |= pixels_right(dc) ? APP_GUI_RUNTIME_DRAW_PIXEL : 0;
    checks |= regions_right() ? APP_GUI_RUNTIME_DRAW_REGION : 0;
    checks |= stack_balanced ? APP_GUI_RUNTIME_DRAW_STACK_BALANCE : 0;
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
