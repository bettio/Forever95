/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Painting a 16-bit window: UpdateWindow sends WM_PAINT, whose BeginPaint
 * gives a DC and PAINTSTRUCT with the client area to paint; FillRect,
 * FrameRect and DrawText draw there, DrawText's DT_CALCRECT measuring;
 * GetDC reads the pixels back outside WM_PAINT; InvalidateRect brings a
 * second WM_PAINT for its rectangle alone, and ValidateRect none.
 */
#include "kit.h"

const char w16_name[] = "W16PAINT";

static const char text[] = "Painted";
static int paints;
static PAINTSTRUCT first;
static HDC first_dc;
static RECT second;
static RECT calc;
static int calc_height;
static int fill_answer;

LRESULT FAR PASCAL __export W16PaintProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    if (msg == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT box;

        if (++paints == 1) {
            first = ps;
            first_dc = dc;
            SetRect(&box, 50, 30, 90, 50);
            fill_answer = FillRect(dc, &box, GetStockObject(BLACK_BRUSH));
            SetRect(&box, 60, 5, 80, 15);
            FrameRect(dc, &box, GetStockObject(BLACK_BRUSH));
            SetRect(&calc, 2, 2, 2, 2);
            calc_height = DrawText(dc, text, -1, &calc, DT_CALCRECT | DT_SINGLELINE);
            DrawText(dc, text, 7, &calc, DT_SINGLELINE);
        } else {
            second = ps.rcPaint;
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wp, lp);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    WNDCLASS wc;
    HWND hwnd;
    HDC dc;
    RECT box;

    wc.style = 0;
    wc.lpfnWndProc = W16PaintProc;
    wc.cbClsExtra = 0;
    wc.cbWndExtra = 0;
    wc.hInstance = instance;
    wc.hIcon = NULL;
    wc.hCursor = NULL;
    wc.hbrBackground = (HBRUSH) (COLOR_WINDOW + 1);
    wc.lpszMenuName = NULL;
    wc.lpszClassName = "W16PAINT";
    RegisterClass(&wc);
    hwnd = CreateWindow("W16PAINT", "Paint", WS_POPUP | WS_VISIBLE, 10, 10, 100, 60, NULL, NULL,
                        instance, NULL);
    UpdateWindow(hwnd);

    w16_line("first");
    w16_dec("paints", paints);
    w16_dec("dc", first.hdc == first_dc && first_dc != NULL);
    w16_dec("erase", first.fErase);
    w16_dec("left", first.rcPaint.left);
    w16_dec("top", first.rcPaint.top);
    w16_dec("right", first.rcPaint.right);
    w16_dec("bottom", first.rcPaint.bottom);
    w16_dec("fill", fill_answer != 0);
    w16_dec("height", calc_height);
    w16_dec("calc_top", calc.top);
    w16_dec("calc_bottom", calc.bottom);
    w16_dec("calc_wide", calc.right > calc.left);
    w16_flush();

    dc = GetDC(hwnd);
    w16_line("pixels");
    w16_dec("dc", dc != NULL);
    w16_hex("filled", GetPixel(dc, 60, 40), 8);
    w16_hex("frame", GetPixel(dc, 60, 10), 8);
    w16_hex("in_frame", GetPixel(dc, 65, 10), 8);
    w16_hex("background", GetPixel(dc, 95, 55), 8);
    w16_dec("released", ReleaseDC(hwnd, dc));
    w16_flush();

    SetRect(&box, 10, 10, 30, 20);
    InvalidateRect(hwnd, &box, TRUE);
    w16_line("second");
    w16_dec("pending", GetUpdateRect(hwnd, NULL, FALSE));
    UpdateWindow(hwnd);
    w16_dec("paints", paints);
    w16_dec("left", second.left);
    w16_dec("top", second.top);
    w16_dec("right", second.right);
    w16_dec("bottom", second.bottom);
    InvalidateRect(hwnd, NULL, FALSE);
    ValidateRect(hwnd, NULL);
    w16_dec("after_validate", GetUpdateRect(hwnd, NULL, FALSE));
    UpdateWindow(hwnd);
    w16_dec("still", paints);
    w16_flush();

    DestroyWindow(hwnd);
    return 16;
}
