/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Regions of every shape, what box and kind each has and which points lie in
 * it, regions painted and turned round, polygons drawn several at once, and
 * the region a DC is clipped to. A shape is shown by how many points lie in
 * it and by their sum, each counted by its row and column.
 */
#include "kit.h"

const char w16_name[] = "W16RGNS";

#define WIDE 48
#define HIGH 32

/* GDI's own, which no header names. */
HRGN FAR PASCAL GetClipRgn(HDC);

static HDC memory;

static void region(const char *tag, HRGN hrgn)
{
    RECT box;
    long sum = 0;
    int x, y, count = 0, kind;

    SetRect(&box, 7, 7, 7, 7);
    kind = GetRgnBox(hrgn, &box);
    for (y = -8; y < HIGH; y++) {
        for (x = -8; x < WIDE; x++) {
            if (PtInRegion(hrgn, x, y)) {
                count++;
                sum += (y + 9) * 100 + x + 9;
            }
        }
    }
    w16_line(tag);
    w16_dec("made", hrgn != NULL);
    w16_dec("kind", kind);
    w16_dec("l", box.left);
    w16_dec("t", box.top);
    w16_dec("r", box.right);
    w16_dec("b", box.bottom);
    w16_dec("in", count);
    w16_dec("sum", sum);
    w16_flush();
}

/* What is black on the memory DC's bitmap, which is white again afterwards. */
static void drawn(const char *tag, long answer)
{
    long sum = 0;
    int x, y, count = 0;

    for (y = 0; y < HIGH; y++) {
        for (x = 0; x < WIDE; x++) {
            if (GetPixel(memory, x, y) == 0) {
                count++;
                sum += (y + 1) * 100 + x + 1;
            }
        }
    }
    w16_line(tag);
    w16_dec("answer", answer);
    w16_dec("black", count);
    w16_dec("sum", sum);
    w16_flush();
    PatBlt(memory, 0, 0, WIDE, HIGH, WHITENESS);
}

int w16_main(void)
{
    static POINT star[5] = {{20, 0}, {32, 30}, {2, 11}, {38, 11}, {8, 30}};
    static POINT two[7] = {{2, 2}, {30, 2}, {30, 20}, {2, 20}, {10, 8}, {40, 8}, {24, 28}};
    static POINT closed[10] = {{2, 2}, {30, 2}, {30, 20}, {2, 20}, {2, 2}, {10, 8}, {40, 8}, {24, 28}, {10, 8}, {44, 30}};
    static int counts[2] = {5, 4};
    static int open[2] = {4, 3};
    static int last_open[2] = {5, 3};
    static int one_more[3] = {5, 4, 1};
    RECT box;
    HRGN triangle, same, other, clip;
    HBITMAP bitmap = CreateBitmap(WIDE, HIGH, 1, 1, NULL);

    memory = CreateCompatibleDC(NULL);
    SelectObject(memory, bitmap);
    PatBlt(memory, 0, 0, WIDE, HIGH, WHITENESS);

    triangle = CreatePolygonRgn(two + 4, 3, ALTERNATE);
    region("triangle", triangle);
    region("star", CreatePolygonRgn(star, 5, ALTERNATE));
    region("filled", CreatePolygonRgn(star, 5, WINDING));
    region("both", CreatePolyPolygonRgn(closed, counts, 2, ALTERNATE));
    region("all", CreatePolyPolygonRgn(closed, counts, 2, WINDING));
    region("open", CreatePolyPolygonRgn(two, open, 2, ALTERNATE));
    region("lastopen", CreatePolyPolygonRgn(closed, last_open, 2, ALTERNATE));
    region("firstopen", CreatePolyPolygonRgn(closed + 1, last_open + 1, 1, ALTERNATE));
    region("apoint", CreatePolyPolygonRgn(closed, one_more, 3, ALTERNATE));
    region("none", CreatePolyPolygonRgn(closed, counts, 0, ALTERNATE));
    region("round", CreateRoundRectRgn(1, 2, 41, 28, 12, 8));
    region("circle", CreateEllipticRgn(-6, -4, 24, 20));
    region("turned", CreateEllipticRgn(24, 20, -6, -4));
    region("nothing", CreateRectRgn(5, 5, 5, 9));
    region("line", CreatePolygonRgn(two, 2, ALTERNATE));

    same = CreatePolygonRgn(two + 4, 3, WINDING);
    other = CreateRectRgn(10, 8, 40, 28);
    w16_line("equal");
    w16_dec("same", EqualRgn(triangle, same));
    w16_dec("itself", EqualRgn(triangle, triangle));
    w16_dec("other", EqualRgn(triangle, other));
    w16_dec("bad", EqualRgn(triangle, (HRGN) 0x7777));
    w16_dec("badbox", GetRgnBox((HRGN) 0x7777, &box));
    w16_dec("badpoint", PtInRegion((HRGN) 0x7777, 12, 9));
    w16_flush();

    SelectObject(memory, GetStockObject(BLACK_BRUSH));
    drawn("paint", PaintRgn(memory, triangle));
    SelectObject(memory, GetStockObject(WHITE_BRUSH));
    drawn("white", PaintRgn(memory, triangle));
    drawn("invert", InvertRgn(memory, triangle));
    SelectObject(memory, GetStockObject(BLACK_BRUSH));
    drawn("polypolygon", PolyPolygon(memory, closed, counts, 2));
    drawn("one", PolyPolygon(memory, closed, counts, 1));
    drawn("open", PolyPolygon(memory, two, open, 2));
    drawn("lastopen", PolyPolygon(memory, closed, last_open, 2));
    drawn("apoint", PolyPolygon(memory, closed, one_more, 3));
    drawn("none", PolyPolygon(memory, closed, counts, 0));
    SetPolyFillMode(memory, WINDING);
    drawn("winding", PolyPolygon(memory, closed, counts, 2));
    drawn("badpaint", PaintRgn(memory, (HRGN) 0x7777));

    w16_line("noclip");
    w16_dec("has", GetClipRgn(memory) != NULL);
    w16_flush();
    SelectClipRgn(memory, triangle);
    w16_line("clipped");
    w16_dec("offset", OffsetClipRgn(memory, -5, 2));
    w16_dec("box", GetClipBox(memory, &box));
    w16_dec("l", box.left);
    w16_dec("t", box.top);
    w16_dec("r", box.right);
    w16_dec("b", box.bottom);
    clip = GetClipRgn(memory);
    w16_dec("has", clip != NULL);
    w16_dec("own", clip != triangle);
    w16_dec("again", clip == GetClipRgn(memory));
    w16_flush();
    region("clipregion", clip);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
