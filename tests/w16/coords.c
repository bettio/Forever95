/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's origins and extents, each in its old form, which answers the pair
 * before in a long, and in the newer one, which writes it; the newer ones
 * given no DC, or a pen for one; points taken to the device's; regions made
 * from rectangles, moved and filled; arcs and pies; and the raster operation
 * read back.
 */
#include "kit.h"

const char w16_name[] = "W16COORD";

static void size_of(const char *tag, BOOL answer, const SIZE *size)
{
    w16_line(tag);
    w16_dec("answer", answer);
    w16_dec("cx", size->cx);
    w16_dec("cy", size->cy);
    w16_flush();
}

static void point_of(const char *tag, BOOL answer, const POINT *point)
{
    w16_line(tag);
    w16_dec("answer", answer);
    w16_dec("x", point->x);
    w16_dec("y", point->y);
    w16_flush();
}

static void old_forms(HDC hdc)
{
    w16_line("old");
    w16_hex("window", SetWindowOrg(hdc, 10, -20), 8);
    w16_hex("window2", SetWindowOrg(hdc, 3, 4), 8);
    w16_hex("moved", OffsetWindowOrg(hdc, 5, -6), 8);
    w16_hex("now", GetWindowOrg(hdc), 8);
    w16_flush();
    w16_line("old_view");
    w16_hex("view", SetViewportOrg(hdc, 7, 8), 8);
    w16_hex("view2", SetViewportOrg(hdc, -1, 2), 8);
    w16_hex("view_ext", SetViewportExt(hdc, 50, 60), 8);
    w16_hex("text_ext", SetViewportExt(hdc, 70, 80), 8);
    w16_flush();
    w16_line("old_bad");
    w16_hex("window", SetWindowOrg(NULL, 1, 1), 8);
    w16_hex("now", GetWindowOrg(NULL), 8);
    w16_flush();
}

/* The newer forms with @p hdc, which is no DC: how many answer TRUE, and whether one wrote. */
static void without_dc(const char *tag, HDC hdc)
{
    POINT point = {77, 77};
    SIZE size = {77, 77};
    int answers = SetWindowOrgEx(hdc, 1, 2, &point) + SetViewportOrgEx(hdc, 1, 2, &point) +
                  OffsetWindowOrgEx(hdc, 1, 2, &point) + MoveToEx(hdc, 1, 2, &point) +
                  SetWindowExtEx(hdc, 1, 2, &size) + SetViewportExtEx(hdc, 1, 2, &size) +
                  SetWindowExtEx(hdc, 0, 0, &size) + ScaleViewportExtEx(hdc, 1, 1, 1, 1, &size);

    w16_line(tag);
    w16_dec("set", answers);
    w16_dec("x", point.x);
    w16_dec("cx", size.cx);
    answers = GetWindowOrgEx(hdc, &point) + GetCurrentPositionEx(hdc, &point) +
              GetWindowExtEx(hdc, &size) + GetViewportExtEx(hdc, &size);
    w16_dec("read", answers);
    w16_dec("x", point.x);
    w16_dec("cx", size.cx);
    w16_flush();
}

static void new_forms(HDC hdc)
{
    POINT point;
    SIZE size;

    SetMapMode(hdc, MM_ANISOTROPIC);
    size.cx = size.cy = -7;
    size_of("window_ext", SetWindowExtEx(hdc, 200, 300, &size), &size);
    size_of("window_ext2", SetWindowExtEx(hdc, 100, 50, &size), &size);
    size_of("view_ext", SetViewportExtEx(hdc, 400, 100, &size), &size);
    size_of("view_ext2", SetViewportExtEx(hdc, 200, -100, &size), &size);
    size_of("get_window", GetWindowExtEx(hdc, &size), &size);
    size_of("get_view", GetViewportExtEx(hdc, &size), &size);
    size_of("scale", ScaleViewportExtEx(hdc, 3, 2, 1, 4, &size), &size);
    size_of("scaled", GetViewportExtEx(hdc, &size), &size);
    size_of("nought", SetWindowExtEx(hdc, 0, 5, &size), &size);
    size_of("kept", GetWindowExtEx(hdc, &size), &size);
    size.cx = size.cy = -7;
    size_of("nought_view", SetViewportExtEx(hdc, 5, 0, &size), &size);
    point.x = point.y = -7;
    point_of("window_org", SetWindowOrgEx(hdc, 11, 12, &point), &point);
    point_of("window_move", OffsetWindowOrgEx(hdc, -1, 5, &point), &point);
    point_of("view_org", SetViewportOrgEx(hdc, 21, 22, &point), &point);
    point_of("move", MoveToEx(hdc, 31, 32, &point), &point);
    point_of("move2", MoveToEx(hdc, 33, 34, &point), &point);
    w16_line("no_pair");
    w16_dec("window", SetWindowOrgEx(hdc, 10, 17, NULL));
    w16_dec("view", SetViewportExtEx(hdc, 300, -25, NULL));
    w16_dec("move", MoveToEx(hdc, 35, 36, NULL));
    w16_hex("at", GetCurrentPosition(hdc), 8);
    w16_flush();
    size.cx = size.cy = -7;
    size_of("bad", GetWindowExtEx(NULL, &size), &size);
    without_dc("no_dc", NULL);
    without_dc("pen", (HDC) GetStockObject(BLACK_PEN));
}

static void to_device(HDC hdc)
{
    static POINT points[40];
    int index;

    for (index = 0; index < 40; index++) {
        points[index].x = 10 + index;
        points[index].y = 17 - index;
    }
    w16_line("points");
    w16_dec("answer", LPtoDP(hdc, points, 40));
    w16_dec("x0", points[0].x);
    w16_dec("y0", points[0].y);
    w16_dec("x1", points[1].x);
    w16_dec("y4", points[4].y);
    w16_dec("x39", points[39].x);
    w16_dec("y39", points[39].y);
    w16_dec("none", LPtoDP(hdc, points, 0));
    w16_flush();
}

static void regions(HDC hdc)
{
    HBRUSH red = CreateSolidBrush(RGB(255, 0, 0));
    HRGN square;
    HRGN round;
    RECT box;

    SetRect(&box, 5, 5, 25, 25);
    square = CreateRectRgnIndirect(&box);
    SetRect(&box, 40, 5, 60, 25);
    round = CreateEllipticRgnIndirect(&box);
    w16_line("region");
    w16_dec("square", square != NULL);
    w16_dec("round", round != NULL);
    w16_dec("moved", OffsetRgn(square, 3, -2));
    w16_dec("bad", OffsetRgn(NULL, 1, 1));
    w16_dec("filled", FillRgn(hdc, square, red));
    w16_dec("filled2", FillRgn(hdc, round, red));
    w16_dec("unfilled", FillRgn(hdc, NULL, red));
    w16_flush();
    w16_line("fill");
    w16_hex("before", GetPixel(hdc, 7, 10), 6);
    w16_hex("first", GetPixel(hdc, 8, 3), 6);
    w16_hex("last", GetPixel(hdc, 27, 22), 6);
    w16_hex("after", GetPixel(hdc, 28, 22), 6);
    w16_hex("corner", GetPixel(hdc, 41, 6), 6);
    w16_hex("middle", GetPixel(hdc, 50, 15), 6);
    w16_flush();
    DeleteObject(square);
    DeleteObject(round);
    DeleteObject(red);
}

/* Which quarters of a circle of 30 whose box begins at @p left have a black pixel, the top left first. */
static int quarters(HDC hdc, int left)
{
    int found = 0;
    int x;
    int y;

    for (y = 2; y < 32; y++) {
        for (x = 0; x < 30; x++) {
            if (GetPixel(hdc, left + x, y) == 0L && x != 14 && x != 15 && y != 16 && y != 17) {
                found |= (x < 15 ? 1 : 2) << (y < 17 ? 0 : 2);
            }
        }
    }

    return found;
}

/* A quarter of a circle, from three o'clock to twelve: its line alone, then with its two radii. */
static void arcs(HDC hdc)
{
    HBRUSH blue = CreateSolidBrush(RGB(0, 0, 255));

    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
    SelectObject(hdc, blue);
    w16_line("arc");
    w16_dec("arc", Arc(hdc, 2, 2, 32, 32, 40, 17, 17, 0));
    w16_dec("quarters", quarters(hdc, 2));
    w16_hex("inside", GetPixel(hdc, 22, 12), 6);
    w16_dec("pie", Pie(hdc, 42, 2, 72, 32, 80, 17, 57, 0));
    w16_dec("quarters2", quarters(hdc, 42));
    w16_hex("filled", GetPixel(hdc, 62, 12), 6);
    w16_hex("rest", GetPixel(hdc, 52, 22), 6);
    w16_dec("bad", Pie(NULL, 0, 0, 9, 9, 9, 0, 0, 9));
    w16_flush();
    SelectObject(hdc, GetStockObject(WHITE_BRUSH));
    DeleteObject(blue);
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 100, 40);
    HBITMAP was = SelectObject(hdc, bitmap);
    int saved = SaveDC(hdc);

    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
    old_forms(hdc);
    new_forms(hdc);
    to_device(hdc);
    RestoreDC(hdc, saved);
    regions(hdc);
    arcs(hdc);

    w16_line("rop");
    w16_dec("first", GetROP2(hdc));
    SetROP2(hdc, R2_XORPEN);
    w16_dec("second", GetROP2(hdc));
    w16_dec("bad", GetROP2(NULL));
    w16_flush();

    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
