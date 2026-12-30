/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What Visual Basic's animated buttons and outlines draw with: a window's
 * extent in its old form, areas filled up to a colour or as far as one goes,
 * and the entry of a palette that is nearest to a colour.
 */
#include "kit.h"

const char w16_name[] = "W16FLOOD";

#define SIDE 20

static int count_of(HDC hdc, COLORREF color)
{
    int count = 0;
    int x;
    int y;

    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            count += GetPixel(hdc, x, y) == color;
        }
    }

    return count;
}

static void extents(HDC hdc)
{
    SIZE size;

    w16_line("extent");
    w16_hex("as_text", SetWindowExt(hdc, 30, 40), 8);
    SetMapMode(hdc, MM_ANISOTROPIC);
    w16_hex("first", SetWindowExt(hdc, 200, 300), 8);
    w16_hex("second", SetWindowExt(hdc, 100, -50), 8);
    w16_hex("nought", SetWindowExt(hdc, 0, 5), 8);
    GetWindowExtEx(hdc, &size);
    w16_dec("cx", size.cx);
    w16_dec("cy", size.cy);
    w16_hex("none", SetWindowExt(NULL, 1, 1), 8);
    w16_flush();
    SetMapMode(hdc, MM_TEXT);
}

static void filled(HDC hdc, const char *tag, COLORREF brush, int x, int y, COLORREF color, UINT type)
{
    HBRUSH made = CreateSolidBrush(brush);
    HBRUSH was = SelectObject(hdc, made);

    w16_line(tag);
    w16_dec("answer", ExtFloodFill(hdc, x, y, color, type));
    w16_dec("filled", count_of(hdc, brush));
    w16_flush();
    SelectObject(hdc, was);
    DeleteObject(made);
}

static void nearest(void)
{
    static struct
    {
        WORD version;
        WORD count;
        PALETTEENTRY entries[4];
    } made = {0x300, 4, {{0, 0, 0, 0}, {255, 255, 255, 0}, {255, 0, 0, 0}, {0, 128, 0, 0}}};
    HPALETTE palette = CreatePalette((LOGPALETTE *) &made);

    w16_line("nearest");
    w16_dec("red", GetNearestPaletteIndex(palette, RGB(250, 10, 10)));
    w16_dec("green", GetNearestPaletteIndex(palette, RGB(0, 100, 0)));
    w16_dec("dark", GetNearestPaletteIndex(palette, RGB(20, 20, 20)));
    w16_dec("light", GetNearestPaletteIndex(palette, RGB(200, 200, 220)));
    w16_flush();
    DeleteObject(palette);
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, SIDE, SIDE);
    HBITMAP was = SelectObject(hdc, bitmap);
    HBRUSH brush;

    ReleaseDC(NULL, screen);
    extents(hdc);
    PatBlt(hdc, 0, 0, SIDE, SIDE, WHITENESS);
    brush = SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, 5, 5, 15, 15);
    SelectObject(hdc, brush);
    filled(hdc, "to_border", RGB(255, 0, 0), 10, 10, RGB(0, 0, 0), FLOODFILLBORDER);
    filled(hdc, "surface", RGB(0, 0, 255), 1, 1, RGB(255, 255, 255), FLOODFILLSURFACE);
    filled(hdc, "on_border", RGB(0, 255, 0), 5, 5, RGB(0, 0, 0), FLOODFILLBORDER);
    filled(hdc, "other_surface", RGB(0, 255, 0), 10, 10, RGB(0, 0, 0), FLOODFILLSURFACE);
    filled(hdc, "outside", RGB(0, 255, 0), 30, 30, RGB(0, 0, 0), FLOODFILLBORDER);
    filled(hdc, "all", RGB(0, 255, 0), 10, 10, RGB(1, 2, 3), FLOODFILLBORDER);
    nearest();
    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
