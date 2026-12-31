/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A palette's entries set, animated and added to, a brush's origin, a brush
 * of a packed bitmap, and what a handle names, as GDI answers a 16-bit
 * program.
 */
#include "kit.h"

const char w16_name[] = "W16PALS";

typedef struct
{
    WORD version;
    WORD count;
    PALETTEENTRY entries[4];
} FourColors;

static void entries(const char *tag, HPALETTE palette, UINT from, UINT count)
{
    /* The colours alone: GDI32 gives no entry's flags back. */
    static const char *const names[] = {"e0", "e1", "e2", "e3", "e4", "e5"};
    PALETTEENTRY read[6];
    UINT i, got;

    for (i = 0; i < 6; i++) {
        read[i].peRed = read[i].peGreen = read[i].peBlue = read[i].peFlags = 0x55;
    }
    got = GetPaletteEntries(palette, from, count, read);
    w16_line(tag);
    w16_dec("got", got);
    for (i = 0; i < count && i < 6; i++) {
        w16_hex(names[i], ((DWORD) read[i].peRed << 16) | ((WORD) read[i].peGreen << 8) |
                              read[i].peBlue, 6);
    }
    w16_flush();
}

/* The black points of a 16 by 8 square filled with a brush, a row's as bits. */
static void filled(const char *tag, HDC memory, HBRUSH brush)
{
    static const char *const names[] = {"r0", "r1", "r2", "r3", "r4", "r5", "r6", "r7"};
    HBRUSH before = SelectObject(memory, brush);
    int x, y;

    PatBlt(memory, 0, 0, 16, 8, PATCOPY);
    w16_line(tag);
    w16_dec("made", brush != NULL);
    for (y = 0; y < 8; y++) {
        WORD row = 0;

        for (x = 0; x < 16; x++) {
            row = (WORD) (row << 1 | (GetPixel(memory, x, y) == 0));
        }
        w16_hex(names[y], row, 4);
    }
    w16_flush();
    SelectObject(memory, before);
}

/* A packed DIB of 8 by 8 pixels, a bit each, in a block of global memory. */
static HGLOBAL packed(void)
{
    static const BYTE rows[8] = {0x01, 0x03, 0x07, 0x0F, 0x1F, 0x3F, 0x7F, 0xF0};
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, sizeof(BITMAPINFOHEADER) + 8 + 32);
    LPBYTE at = GlobalLock(block);
    LPBITMAPINFOHEADER header = (LPBITMAPINFOHEADER) at;
    int row;

    header->biSize = sizeof(*header);
    header->biWidth = 8;
    header->biHeight = 8;
    header->biPlanes = 1;
    header->biBitCount = 1;
    at[sizeof(*header) + 4] = at[sizeof(*header) + 5] = at[sizeof(*header) + 6] = 0xFF;
    for (row = 0; row < 8; row++) {
        at[sizeof(*header) + 8 + 4 * row] = rows[row];
    }
    GlobalUnlock(block);

    return block;
}

int w16_main(void)
{
    static FourColors four = {0x300,
                              4,
                              {{1, 2, 3, 0}, {4, 5, 6, PC_RESERVED}, {7, 8, 9, 0}, {10, 11, 12, PC_NOCOLLAPSE}}};
    static PALETTEENTRY two[2] = {{0x11, 0x22, 0x33, PC_RESERVED}, {0x44, 0x55, 0x66, 0}};
    HPALETTE palette = CreatePalette((LPLOGPALETTE) &four);
    HDC screen = GetDC(NULL);
    HDC memory = CreateCompatibleDC(NULL);
    HBITMAP bitmap = CreateBitmap(16, 8, 1, 1, NULL);
    HGLOBAL dib = packed();
    HBRUSH brush;
    LOGBRUSH told;
    POINT origin;
    int count = 0;
    int at;
    HDC again;

    SelectObject(memory, bitmap);
    entries("made", palette, 0, 4);
    w16_line("set");
    w16_dec("set", SetPaletteEntries(palette, 2, 2, two));
    w16_dec("past", SetPaletteEntries(palette, 3, 2, two));
    w16_dec("beyond", SetPaletteEntries(palette, 9, 2, two));
    w16_dec("bad", SetPaletteEntries((HPALETTE) 0x7777, 0, 2, two));
    w16_flush();
    entries("afterset", palette, 0, 4);
    AnimatePalette(palette, 0, 2, two);
    entries("animated", palette, 0, 4);
    w16_line("resize");
    w16_dec("more", ResizePalette(palette, 6));
    GetObject(palette, sizeof(count), &count);
    w16_dec("count", count);
    w16_dec("bad", ResizePalette((HPALETTE) 0x7777, 6));
    w16_flush();
    entries("resized", palette, 0, 6);
    w16_line("less");
    w16_dec("less", ResizePalette(palette, 2));
    GetObject(palette, sizeof(count), &count);
    w16_dec("count", count);
    w16_flush();
    w16_line("system");
    w16_dec("use", GetSystemPaletteUse(screen));
    w16_dec("set", SetSystemPaletteUse(screen, SYSPAL_NOSTATIC));
    w16_dec("then", GetSystemPaletteUse(screen));
    w16_dec("back", SetSystemPaletteUse(screen, SYSPAL_STATIC));
    w16_flush();

    w16_line("origin");
    w16_hex("first", GetBrushOrg(memory), 8);
    w16_hex("before", SetBrushOrg(memory, 3, 5), 8);
    w16_hex("then", GetBrushOrg(memory), 8);
    origin.x = origin.y = 99;
    w16_dec("ex", GetBrushOrgEx(memory, &origin));
    w16_dec("x", origin.x);
    w16_dec("y", origin.y);
    SetBrushOrg(memory, 0, 0);
    w16_flush();

    brush = CreateDIBPatternBrush(dib, DIB_RGB_COLORS);
    filled("pattern", memory, brush);
    GetObject(brush, sizeof(told), &told);
    w16_line("brush");
    w16_dec("style", told.lbStyle);
    w16_dec("bad", CreateDIBPatternBrush((HGLOBAL) 0x7777, DIB_RGB_COLORS) != NULL);
    w16_flush();

    w16_line("object");
    w16_dec("brush", IsGDIObject(brush) != 0);
    w16_dec("palette", IsGDIObject(palette) != 0);
    w16_dec("bitmap", IsGDIObject(bitmap) != 0);
    w16_dec("stock", IsGDIObject(GetStockObject(BLACK_PEN)) != 0);
    w16_dec("dc", IsGDIObject(memory) != 0);
    w16_dec("null", IsGDIObject(NULL) != 0);
    w16_dec("bad", IsGDIObject((HGDIOBJ) 0x7777) != 0);
    DeleteObject(brush);
    w16_dec("deleted", IsGDIObject(brush) != 0);
    w16_flush();

    /* So many that the last has a number that another had before it. */
    for (at = 0; at < 1000; at++) {
        DeleteDC(CreateCompatibleDC(NULL));
    }
    again = CreateCompatibleDC(NULL);
    w16_line("again");
    w16_dec("dc", IsGDIObject(again) != 0);
    DeleteDC(again);
    w16_dec("gone", IsGDIObject(again) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
