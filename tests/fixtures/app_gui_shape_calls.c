/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's calls that a program of Windows 3.1's time still makes beside the
 * newer ones: regions with round corners and from a RECT, a pen from a LOGPEN,
 * a brush from a DIB in a global block, a discardable bitmap, and the printer's
 * call that Windows 95 left unbuilt.
 */

#include "app_answers.h"

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    unsigned int style;
    long width;
    long unused;
    unsigned long color;
} LOGPEN;

typedef struct
{
    long type;
    long width;
    long height;
    long width_bytes;
    unsigned short planes;
    unsigned short bits;
    void *memory;
} BITMAP;

/* A packed DIB of 8 rows, a bit a pixel, each row filled to a DWORD. */
typedef struct
{
    unsigned long size;
    long width;
    long height;
    unsigned short planes;
    unsigned short bits;
    unsigned long unused[6];
    unsigned long colors[2];
    unsigned long rows[8];
} PackedDib;

#define COMPLEXREGION 3
#define PS_SOLID 0U
#define PS_NULL 5U
#define GMEM_MOVEABLE 2U
#define DIB_RGB_COLORS 0U
#define PATCOPY 0x00F00021UL
#define OBJ_PEN 1UL
#define ERROR_CALL_NOT_IMPLEMENTED 120UL
#define UNTOUCHED 0x5A5AUL

#define LEFT 10
#define TOP 20
#define RIGHT 111
#define BOTTOM 81

__declspec(dllimport) __declspec(noreturn) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void *__stdcall GlobalAlloc(unsigned int uFlags, unsigned long dwBytes);
__declspec(dllimport) void *__stdcall GlobalFree(void *hMem);
__declspec(dllimport) void *__stdcall GlobalLock(void *hMem);
__declspec(dllimport) int __stdcall GlobalUnlock(void *hMem);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);

__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateDIBPatternBrush(void *hglbDIBPacked,
                                                            unsigned int fuColorSpec);
__declspec(dllimport) void *__stdcall CreateDiscardableBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateEllipticRgn(int nLeft, int nTop, int nRight,
                                                        int nBottom);
__declspec(dllimport) void *__stdcall CreateEllipticRgnIndirect(const RECT *lprc);
__declspec(dllimport) void *__stdcall CreatePenIndirect(const LOGPEN *lplgpn);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeft, int nTop, int nRight, int nBottom);
__declspec(dllimport) void *__stdcall CreateRoundRectRgn(int nLeft, int nTop, int nRight,
                                                         int nBottom, int nWidth, int nHeight);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall DeviceCapabilitiesExA(const char *, const char *,
                                                                    const char *, int, char *,
                                                                    const void *);
__declspec(dllimport) int __stdcall EqualRgn(void *hSrcRgn1, void *hSrcRgn2);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *hgdiobj);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall PtInRegion(void *hrgn, int X, int Y);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);

/* Whether two regions just made are the same one; both are let go. */
static unsigned long same(void *one, void *other)
{
    unsigned long equal = one != 0 && other != 0 && EqualRgn(one, other) != 0;

    DeleteObject(one);
    DeleteObject(other);

    return equal;
}

static void *round_box(int corner_width, int corner_height)
{
    return CreateRoundRectRgn(LEFT, TOP, RIGHT, BOTTOM, corner_width, corner_height);
}

static void regions(void)
{
    static const RECT given = {LEFT, TOP, RIGHT, BOTTOM};
    void *round = round_box(20, 16);
    RECT box = {0, 0, 0, 0};

    /* Like an ellipse, it leaves the box's last column and row out. */
    expect("round corners, kind", (unsigned long) GetRgnBox(round, &box), COMPLEXREGION);
    expect("round corners, left", (unsigned long) box.left, LEFT);
    expect("round corners, top", (unsigned long) box.top, TOP);
    expect("round corners, right", (unsigned long) box.right, RIGHT - 1);
    expect("round corners, bottom", (unsigned long) box.bottom, BOTTOM - 1);
    expect("a corner", (unsigned long) PtInRegion(round, LEFT, TOP), 0);
    expect("the corner across", (unsigned long) PtInRegion(round, RIGHT - 2, BOTTOM - 2), 0);
    expect("the top side", (unsigned long) PtInRegion(round, LEFT + 10, TOP), 1);
    expect("the left side", (unsigned long) PtInRegion(round, LEFT, TOP + 8), 1);
    expect("the bottom side", (unsigned long) PtInRegion(round, RIGHT - 12, BOTTOM - 2), 1);
    expect("the right side", (unsigned long) PtInRegion(round, RIGHT - 2, BOTTOM - 10), 1);
    DeleteObject(round);

    expect("corners as large as the box",
           same(round_box(RIGHT - LEFT, BOTTOM - TOP),
                CreateEllipticRgn(LEFT, TOP, RIGHT, BOTTOM)), 1);
    expect("corners larger than the box",
           same(round_box(500, 400), CreateEllipticRgn(LEFT, TOP, RIGHT, BOTTOM)), 1);
    expect("corners with no width",
           same(round_box(0, 16), CreateRectRgn(LEFT, TOP, RIGHT, BOTTOM)), 1);
    expect("corners with no height",
           same(round_box(20, 0), CreateRectRgn(LEFT, TOP, RIGHT, BOTTOM)), 1);
    expect("a box given backwards",
           same(CreateRoundRectRgn(RIGHT, BOTTOM, LEFT, TOP, 20, 16), round_box(20, 16)), 1);
    expect("a box a pixel wide", CreateRoundRectRgn(5, 5, 6, 40, 4, 4) != 0, 0);
    expect("a box a pixel high", CreateRoundRectRgn(5, 5, 40, 6, 4, 4) != 0, 0);
    expect("an ellipse a pixel wide", CreateEllipticRgn(5, 5, 6, 40) != 0, 0);

    expect("an ellipse from a RECT",
           same(CreateEllipticRgnIndirect(&given), CreateEllipticRgn(LEFT, TOP, RIGHT, BOTTOM)),
           1);
}

static void pen(unsigned int style, long width)
{
    const LOGPEN given = {style, width, 0, 0x00336699UL};
    void *made = CreatePenIndirect(&given);
    LOGPEN read = {0, 0, 0, 0};

    expect("the pen's kind", GetObjectType(made), OBJ_PEN);
    expect("the pen's size", (unsigned long) GetObjectA(made, sizeof(read), &read), sizeof(read));
    expect("the pen's style", read.style, style);
    expect("the pen's width", (unsigned long) read.width, (unsigned long) width);
    expect("the pen's colour", read.color, 0x00336699UL);
    DeleteObject(made);
}

/* A checkerboard in two colours, drawn after the block that gave it has gone. */
static void brush(void *screen, void *dc)
{
    static const PackedDib board = {
        40, 8, 8, 1, 1, {0, 0, 0, 0, 0, 0}, {0x00FF0000UL, 0x0000FF00UL},
        {0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA},
    };
    void *block = GlobalAlloc(GMEM_MOVEABLE, sizeof(board));
    PackedDib *packed = GlobalLock(block);
    void *bitmap = CreateDiscardableBitmap(screen, 16, 24);
    BITMAP read = {0, 0, 0, 0, 0, 0, 0};
    void *made;
    void *old_brush;
    void *old_bitmap;

    *packed = board;
    GlobalUnlock(block);
    made = CreateDIBPatternBrush(block, DIB_RGB_COLORS);
    GlobalFree(block);

    expect("the bitmap's size", (unsigned long) GetObjectA(bitmap, sizeof(read), &read),
           sizeof(read));
    expect("the bitmap's width", (unsigned long) read.width, 16);
    expect("the bitmap's height", (unsigned long) read.height, 24);
    expect("the bitmap's depth", read.bits, 32);

    old_bitmap = SelectObject(dc, bitmap);
    old_brush = SelectObject(dc, made);
    expect("the brush drawn", (unsigned long) PatBlt(dc, 0, 0, 16, 16, PATCOPY), 1);
    /* The last row is the first of the DIB: 0x55, whose top bit is clear. */
    expect("its lower left", GetPixel(dc, 0, 7), 0x000000FFUL);
    expect("beside it", GetPixel(dc, 1, 7), 0x0000FF00UL);
    expect("above it", GetPixel(dc, 0, 6), 0x0000FF00UL);
    expect("again after 8 pixels", GetPixel(dc, 8, 15), 0x000000FFUL);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_bitmap);
    expect("the brush let go", (unsigned long) DeleteObject(made), 1);
    expect("the bitmap let go", (unsigned long) DeleteObject(bitmap), 1);
}

void mainCRTStartup(void)
{
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);

    regions();
    pen(PS_SOLID, 3);
    pen(PS_NULL, 1);
    brush(screen, dc);

    SetLastError(UNTOUCHED);
    expect("the printer's call", DeviceCapabilitiesExA("a", "b", "c", 1, 0, 0), 0);
    expect("the printer's error", GetLastError(), ERROR_CALL_NOT_IMPLEMENTED);

    DeleteDC(dc);
    ReleaseDC(0, screen);
    answers_end();
}
