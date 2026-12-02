/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's pens, arcs, state and font calls MFC and Paint import that GDI here
 * lacked (ADR-250): what each answers and, where it draws, the pixels it
 * leaves in a memory DC. The rules no probe measured yet are PROVISIONAL.
 * It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    unsigned int lbStyle;
    unsigned long lbColor;
    long lbHatch;
} LOGBRUSH;

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Arc(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXStartArc, int nYStartArc,
                                        int nXEndArc, int nYEndArc);
__declspec(dllimport) void *__stdcall ExtCreatePen(unsigned long dwPenStyle, unsigned long dwWidth,
                                                  const LOGBRUSH *lplb, unsigned long dwStyleCount,
                                                  const unsigned long *lpStyle);
__declspec(dllimport) int __stdcall SetArcDirection(void *hdc, int ArcDirection);
__declspec(dllimport) int __stdcall ArcTo(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                          int nBottomRect, int nXRadial1, int nYRadial1,
                                          int nXRadial2, int nYRadial2);
__declspec(dllimport) int __stdcall PolyDraw(void *hdc, const POINT *lppt, const unsigned char *lpbTypes,
                                             int cCount);
__declspec(dllimport) int __stdcall SetColorAdjustment(void *hdc, const void *lpca);
__declspec(dllimport) int __stdcall SelectClipPath(void *hdc, int iMode);

#define WHITENESS 0x00FF0062UL
#define BLACK 0x000000UL
#define PS_SOLID 0UL
#define PS_GEOMETRIC 0x00010000UL
#define PS_ENDCAP_FLAT 0x00000200UL
#define BS_SOLID 0
#define AD_COUNTERCLOCKWISE 1
#define AD_CLOCKWISE 2
#define RGN_COPY 5
#define ERROR_CALL_NOT_IMPLEMENTED 120UL

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;
static void *canvas;
static void *canvas_bitmap;

static void canvas_open(void)
{
    canvas = CreateCompatibleDC(screen);
    canvas_bitmap = CreateCompatibleBitmap(screen, 40, 40);
    SelectObject(canvas, canvas_bitmap);
    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
}

static void canvas_close(void)
{
    DeleteDC(canvas);
    DeleteObject(canvas_bitmap);
}

static int black_at(int x, int y)
{
    return GetPixel(canvas, x, y) == BLACK;
}

/* A geometric pen as wide as asked; a cosmetic one wider than one pixel is refused. */
static void check_ext_pen(void)
{
    LOGBRUSH brush = {BS_SOLID, BLACK, 0};
    void *wide;
    void *refused;

    canvas_open();
    CALL(wide = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT, 3, &brush, 0, 0));
    CALL(refused = ExtCreatePen(PS_SOLID, 2, &brush, 0, 0));
    SelectObject(canvas, wide);
    MoveToEx(canvas, 5, 10, 0);
    LineTo(canvas, 25, 10);
    if (wide != 0 && refused == 0 && black_at(15, 10) && black_at(15, 11) && black_at(15, 9) &&
        !black_at(15, 13)) {
        checks |= APP_GUI_GDIS_EXT_PEN;
    }
    canvas_close();
    DeleteObject(wide);
}

/* Counterclockwise from the right to the top is a quarter; clockwise, the other three. */
static void check_arc_direction(void)
{
    int previous;
    int refused;
    int top_right;
    int bottom_left;

    canvas_open();
    Arc(canvas, 2, 2, 32, 32, 32, 17, 17, 2);
    top_right = black_at(27, 6) || black_at(28, 7) || black_at(26, 5);
    bottom_left = black_at(6, 27) || black_at(7, 28) || black_at(5, 26);
    if (!top_right || bottom_left) {
        canvas_close();
        return;
    }
    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
    CALL(previous = SetArcDirection(canvas, AD_CLOCKWISE));
    CALL(refused = SetArcDirection(canvas, 5));
    Arc(canvas, 2, 2, 32, 32, 32, 17, 17, 2);
    top_right = black_at(27, 6) || black_at(28, 7) || black_at(26, 5);
    bottom_left = black_at(6, 27) || black_at(7, 28) || black_at(5, 26);
    if (previous == AD_COUNTERCLOCKWISE && refused == 0 && !top_right && bottom_left) {
        checks |= APP_GUI_GDIS_ARC_DIRECTION;
    }
    canvas_close();
}

/* ArcTo, PolyDraw and SetColorAdjustment are Windows 95's failing stubs. */
static void check_stubs(void)
{
    static const POINT points[2] = {{1, 1}, {2, 2}};
    static const unsigned char types[2] = {6, 2};
    static unsigned char adjustment[24];
    int arc_to;
    int poly_draw;
    int adjust;
    unsigned long errors[3];

    canvas_open();
    SetLastError(0);
    CALL(arc_to = ArcTo(canvas, 0, 0, 10, 10, 10, 5, 5, 0));
    errors[0] = GetLastError();
    SetLastError(0);
    CALL(poly_draw = PolyDraw(canvas, points, types, 2));
    errors[1] = GetLastError();
    SetLastError(0);
    CALL(adjust = SetColorAdjustment(canvas, adjustment));
    errors[2] = GetLastError();
    if (!arc_to && !poly_draw && !adjust && errors[0] == ERROR_CALL_NOT_IMPLEMENTED &&
        errors[1] == ERROR_CALL_NOT_IMPLEMENTED && errors[2] == ERROR_CALL_NOT_IMPLEMENTED) {
        checks |= APP_GUI_GDIS_STUBS;
    }

    /* No path was begun, so there is none to clip by. */
    if (!SelectClipPath(canvas, RGN_COPY)) {
        checks |= APP_GUI_GDIS_CLIP_PATH;
    }
    canvas_close();
}

void mainCRTStartup(void)
{
    CALL(screen = GetDC(0));

    check_ext_pen();
    check_arc_direction();
    check_stubs();

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_GDIS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
