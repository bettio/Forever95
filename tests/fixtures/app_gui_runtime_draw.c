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
 * SetPixelV inside the bitmap, outside it, outside the clip and with no DC.
 * It reports in its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

void mainCRTStartup(void)
{
    void *dc = CreateCompatibleDC(0);
    void *bitmap = CreateBitmap(SIDE, SIDE, 1, 32, 0);
    void *old = SelectObject(dc, bitmap);
    unsigned long checks = 0;

    PatBlt(dc, 0, 0, SIDE, SIDE, WHITENESS);
    checks |= pixels_right(dc) ? APP_GUI_RUNTIME_DRAW_PIXEL : 0;
    checks |= stack_balanced ? APP_GUI_RUNTIME_DRAW_STACK_BALANCE : 0;
    SelectObject(dc, old);
    DeleteObject(bitmap);
    DeleteDC(dc);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
