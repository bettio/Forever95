/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A DC's state as a program changes and keeps it, in a 32x32 memory DC as
 * Q36RGN used one: SaveDC's levels and what RestoreDC brings back (Q36RGN
 * savedc), MM_TEXT's window and viewport origins moving what is drawn and
 * what LPtoDP and DPtoLP answer (Q36RGN origin), and lines and rectangles
 * drawn with SetROP2's mixes. One bit per rule that held, with the
 * app_checks signature (ADR-029).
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

#define TRANSPARENT 1
#define OPAQUE 2
#define TA_RIGHT 2U
#define TA_BOTTOM 8U
#define R2_NOT 6
#define R2_XORPEN 7
#define R2_COPYPEN 13
#define WHITENESS 0x00FF0062UL
#define WHITE_BRUSH 0
#define BLACK_BRUSH 4
#define WHITE_PEN 6
#define BLACK_PEN 7
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define RED 0x000000FFUL
#define SIZE 32

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int iBkMode);
__declspec(dllimport) int __stdcall GetBkMode(void *hdc);
__declspec(dllimport) unsigned int __stdcall SetTextAlign(void *hdc, unsigned int fMode);
__declspec(dllimport) unsigned int __stdcall GetTextAlign(void *hdc);
__declspec(dllimport) int __stdcall GetCurrentPositionEx(void *hdc, POINT *lpPoint);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall SetROP2(void *hdc, int fnDrawMode);
__declspec(dllimport) int __stdcall GetROP2(void *hdc);
__declspec(dllimport) int __stdcall SetWindowOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetWindowOrgEx(void *hdc, POINT *lpPoint);
__declspec(dllimport) int __stdcall OffsetWindowOrgEx(void *hdc, int nXOffset, int nYOffset,
                                                      POINT *lpPoint);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LPtoDP(void *hdc, POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall DPtoLP(void *hdc, POINT *lpPoints, int nCount);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *dc;
static void *red_brush;

/* What Q36RGN's state lines read: text, background mode, mix, alignment, origin, position, brush. */
typedef struct
{
    unsigned long text;
    int bk;
    int rop2;
    unsigned int align;
    POINT origin;
    POINT position;
    int red;
} State;

static void read_state(State *state)
{
    void *brush;

    CALL(state->text = GetTextColor(dc));
    CALL(state->bk = GetBkMode(dc));
    CALL(state->rop2 = GetROP2(dc));
    CALL(state->align = GetTextAlign(dc));
    CALL(GetWindowOrgEx(dc, &state->origin));
    CALL(GetCurrentPositionEx(dc, &state->position));
    /* Which brush is selected, read by putting the white one in and back. */
    CALL(brush = SelectObject(dc, GetStockObject(WHITE_BRUSH)));
    CALL(SelectObject(dc, brush));
    state->red = brush == red_brush;
}

static int same_state(const State *a, const State *b)
{
    return a->text == b->text && a->bk == b->bk && a->rop2 == b->rop2 && a->align == b->align &&
           a->origin.x == b->origin.x && a->origin.y == b->origin.y &&
           a->position.x == b->position.x && a->position.y == b->position.y && a->red == b->red;
}

/*
 * Q36RGN savedc: two levels, the second popped by -1, a level the DC does
 * not hold refused, 0 popping the first, and nothing left after.
 */
static unsigned long check_levels(void)
{
    State start;
    State set1;
    State now;
    int first;
    int second;
    int back;
    int bad;
    int zero;
    int again;
    int empty;

    read_state(&start);
    CALL(first = SaveDC(dc));
    CALL(SetTextColor(dc, 0x00030201UL));
    CALL(SetBkMode(dc, TRANSPARENT));
    CALL(SetROP2(dc, R2_XORPEN));
    CALL(SetTextAlign(dc, TA_RIGHT | TA_BOTTOM));
    CALL(SetWindowOrgEx(dc, 3, 4, 0));
    CALL(MoveToEx(dc, 7, 8, 0));
    CALL(SelectObject(dc, red_brush));
    read_state(&set1);
    CALL(second = SaveDC(dc));
    CALL(SetTextColor(dc, 0x00060504UL));
    CALL(SetROP2(dc, R2_NOT));
    CALL(SelectObject(dc, GetStockObject(BLACK_BRUSH)));
    CALL(back = RestoreDC(dc, -1));
    read_state(&now);

    int held = start.rop2 == R2_COPYPEN && start.bk == OPAQUE && first == 1 && second == 2 &&
               back != 0 && same_state(&now, &set1) && set1.red && set1.rop2 == R2_XORPEN &&
               set1.origin.x == 3 && set1.origin.y == 4;

    CALL(bad = RestoreDC(dc, 5));
    CALL(zero = RestoreDC(dc, 0));
    read_state(&now);
    CALL(again = RestoreDC(dc, 1));
    CALL(empty = RestoreDC(dc, -1));

    held = held && bad == 0 && zero != 0 && same_state(&now, &start) && again == 0 && empty == 0;

    return held ? APP_GUI_DC_STATE_LEVELS : 0;
}

/* Fill the bitmap white with the origins at 0, as Q36RGN's square does first. */
static void clear(void)
{
    CALL(SaveDC(dc));
    CALL(SetWindowOrgEx(dc, 0, 0, 0));
    CALL(SetViewportOrgEx(dc, 0, 0, 0));
    CALL(PatBlt(dc, 0, 0, SIZE, SIZE, WHITENESS));
    CALL(RestoreDC(dc, -1));
}

/* Where a black logical square 0,0,4,4 lands, as its device corner, with -1 for nowhere. */
static long black_corner(void)
{
    RECT square = {0, 0, 4, 4};
    unsigned long pixel;
    long x;
    long y;
    long corner = -1;

    clear();
    CALL(FillRect(dc, &square, GetStockObject(BLACK_BRUSH)));
    CALL(SaveDC(dc));
    CALL(SetWindowOrgEx(dc, 0, 0, 0));
    CALL(SetViewportOrgEx(dc, 0, 0, 0));
    for (y = SIZE - 1; y >= 0; y--) {
        for (x = SIZE - 1; x >= 0; x--) {
            CALL(pixel = GetPixel(dc, (int) x, (int) y));
            if (pixel == BLACK) {
                corner = y * SIZE + x;
            }
        }
    }
    CALL(RestoreDC(dc, -1));

    return corner;
}

/* Q36RGN origin: plain, a window origin, then one moved by 2, a viewport origin, and both. */
static unsigned long check_origins(void)
{
    POINT points[2];
    POINT old;
    long plain;
    long window;
    long viewport;
    long both;
    int moved;
    int converted;

    plain = black_corner();
    CALL(SetWindowOrgEx(dc, 5, 3, 0));
    window = black_corner();
    CALL(moved = OffsetWindowOrgEx(dc, 2, 2, &old));
    CALL(SetWindowOrgEx(dc, 0, 0, 0));
    CALL(SetViewportOrgEx(dc, 10, 6, 0));
    viewport = black_corner();
    CALL(SetWindowOrgEx(dc, 4, 4, 0));
    both = black_corner();
    points[0].x = 0;
    points[0].y = 0;
    points[1].x = 10;
    points[1].y = 10;
    CALL(converted = LPtoDP(dc, points, 2));

    int held = plain == 0 && window == -1 && moved != 0 && old.x == 5 && old.y == 3 &&
               viewport == 6 * SIZE + 10 && both == 2 * SIZE + 6 && converted != 0 &&
               points[0].x == 6 && points[0].y == 2 && points[1].x == 16 && points[1].y == 12;

    points[0].x = 10;
    points[0].y = 6;
    CALL(converted = DPtoLP(dc, points, 1));
    held = held && converted != 0 && points[0].x == 4 && points[0].y == 4;
    CALL(SetWindowOrgEx(dc, 0, 0, 0));
    CALL(SetViewportOrgEx(dc, 0, 0, 0));

    return held ? APP_GUI_DC_STATE_ORIGINS : 0;
}

/*
 * A mix answers the one before. A white pen mixed by R2_XORPEN into white
 * makes black, and the same line again leaves nothing; R2_NOT inverts a
 * rectangle's outline and inside whatever the pen and brush.
 */
static unsigned long check_mixes(void)
{
    int previous;
    int bad;
    unsigned long first;
    unsigned long second;
    unsigned long cleared;
    unsigned long inverted;
    unsigned long boxed;

    clear();
    CALL(SelectObject(dc, GetStockObject(WHITE_PEN)));
    CALL(previous = SetROP2(dc, R2_XORPEN));
    CALL(bad = SetROP2(dc, 17));
    CALL(MoveToEx(dc, 2, 5, 0));
    CALL(LineTo(dc, 20, 5));
    CALL(first = GetPixel(dc, 10, 5));
    CALL(MoveToEx(dc, 2, 5, 0));
    CALL(LineTo(dc, 20, 5));
    CALL(cleared = GetPixel(dc, 10, 5));
    CALL(SetROP2(dc, R2_NOT));
    CALL(Rectangle(dc, 4, 10, 12, 18));
    CALL(inverted = GetPixel(dc, 4, 10));
    CALL(boxed = GetPixel(dc, 6, 12));
    CALL(SetROP2(dc, R2_COPYPEN));
    CALL(SelectObject(dc, GetStockObject(BLACK_PEN)));
    CALL(MoveToEx(dc, 2, 25, 0));
    CALL(LineTo(dc, 20, 25));
    CALL(second = GetPixel(dc, 10, 25));

    return previous == R2_COPYPEN && bad == 0 && first == BLACK && cleared == WHITE &&
                   inverted == BLACK && boxed == BLACK && second == BLACK
               ? APP_GUI_DC_STATE_MIXES
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    void *screen;
    void *bitmap;

    CALL(screen = GetDC(0));
    CALL(dc = CreateCompatibleDC(screen));
    CALL(bitmap = CreateCompatibleBitmap(screen, SIZE, SIZE));
    CALL(red_brush = CreateSolidBrush(RED));
    if (screen != 0 && dc != 0 && bitmap != 0 && red_brush != 0) {
        CALL(SelectObject(dc, bitmap));
        bits |= check_levels();
        bits |= check_origins();
        bits |= check_mixes();
        CALL(DeleteDC(dc));
        CALL(DeleteObject(bitmap));
        CALL(DeleteObject(red_brush));
    }
    CALL(ReleaseDC(0, screen));
    if (stack_balanced) {
        bits |= APP_GUI_DC_STATE_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
