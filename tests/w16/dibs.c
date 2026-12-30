/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Bitmaps as data: a DIB of 16 colours stretched onto a DC, its rows set
 * into a bitmap and read back in 4, 8 and 24 bits, a header asked for alone,
 * a one-bit bitmap's own bits read and set, and a bitmap that may be
 * discarded.
 */
#include "kit.h"

const char w16_name[] = "W16DIBS";

#define WIDTH 6
#define HEIGHT 4
/* A row of six 4-bit pixels, in a DWORD. */
#define ROW_BYTES 4

typedef struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colors[256];
} Dib;

static Dib dib;
static BYTE bits[HEIGHT * WIDTH * 4];

/* Rows from the bottom: red, green, blue, and one of three pairs. */
static const BYTE rows[HEIGHT * ROW_BYTES] = {0x11, 0x11, 0x11, 0, 0x22, 0x22, 0x22, 0,
                                              0x33, 0x33, 0x33, 0, 0x12, 0x30, 0x12, 0};

static void prepare(void)
{
    static const RGBQUAD table[4] = {{0, 0, 0, 0}, {0, 0, 255, 0}, {0, 255, 0, 0}, {255, 0, 0, 0}};
    int index;

    dib.header.biSize = sizeof(BITMAPINFOHEADER);
    dib.header.biWidth = WIDTH;
    dib.header.biHeight = HEIGHT;
    dib.header.biPlanes = 1;
    dib.header.biBitCount = 4;
    dib.header.biCompression = BI_RGB;
    dib.header.biSizeImage = 0;
    dib.header.biXPelsPerMeter = dib.header.biYPelsPerMeter = 0;
    dib.header.biClrUsed = dib.header.biClrImportant = 0;
    for (index = 0; index < 16; index++) {
        dib.colors[index] = table[index & 3];
    }
}

static void pixels(const char *tag, HDC hdc, int cell)
{
    w16_line(tag);
    w16_hex("a", GetPixel(hdc, 0, 0), 6);
    w16_hex("b", GetPixel(hdc, cell, 0), 6);
    w16_hex("c", GetPixel(hdc, 2 * cell, 0), 6);
    w16_hex("d", GetPixel(hdc, 3 * cell, 0), 6);
    w16_hex("second", GetPixel(hdc, 0, cell), 6);
    w16_hex("third", GetPixel(hdc, 0, 2 * cell), 6);
    w16_hex("last", GetPixel(hdc, 0, 3 * cell), 6);
    w16_hex("out", GetPixel(hdc, WIDTH * cell, 0), 6);
    w16_flush();
    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
}

static void stretched(HDC hdc)
{
    w16_line("stretch");
    w16_dec("rows", StretchDIBits(hdc, 0, 0, WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT, rows,
                                  (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS, SRCCOPY));
    w16_flush();
    pixels("same_size", hdc, 1);
    w16_line("stretch");
    w16_dec("rows", StretchDIBits(hdc, 0, 0, WIDTH * 3, HEIGHT * 3, 0, 0, WIDTH, HEIGHT, rows,
                                  (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS, SRCCOPY));
    w16_flush();
    pixels("three_times", hdc, 3);
    w16_line("stretch");
    w16_dec("inverted", StretchDIBits(hdc, 0, 0, WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT, rows,
                                      (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS, NOTSRCCOPY));
    w16_flush();
    pixels("not", hdc, 1);
}

static void set_and_read(HDC hdc, HDC other)
{
    HBITMAP bitmap = CreateCompatibleBitmap(hdc, WIDTH, HEIGHT);
    HBITMAP was;

    w16_line("set");
    w16_dec("rows", SetDIBits(hdc, bitmap, 0, HEIGHT, rows, (BITMAPINFO FAR *) &dib,
                              DIB_RGB_COLORS));
    w16_flush();
    was = SelectObject(other, bitmap);
    BitBlt(hdc, 0, 0, WIDTH, HEIGHT, other, 0, 0, SRCCOPY);
    SelectObject(other, was);
    pixels("set", hdc, 1);

    w16_line("get4");
    w16_dec("rows", GetDIBits(hdc, bitmap, 0, HEIGHT, bits, (BITMAPINFO FAR *) &dib,
                              DIB_RGB_COLORS));
    w16_hex("same", bits[0] == bits[1] && bits[4] == bits[5] && bits[0] != bits[4], 1);
    w16_dec("size", dib.header.biSizeImage);
    w16_flush();

    prepare();
    dib.header.biBitCount = 24;
    w16_line("get24");
    w16_dec("rows", GetDIBits(hdc, bitmap, 1, 2, bits, (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS));
    w16_hex("b", bits[0], 2);
    w16_hex("g", bits[1], 2);
    w16_hex("r", bits[2], 2);
    w16_hex("next", bits[20], 2);
    w16_hex("next_g", bits[21], 2);
    w16_flush();

    prepare();
    dib.header.biBitCount = 8;
    w16_line("info8");
    w16_dec("rows", GetDIBits(hdc, bitmap, 0, HEIGHT, NULL, (BITMAPINFO FAR *) &dib,
                              DIB_RGB_COLORS));
    w16_dec("size", dib.header.biSizeImage);
    w16_flush();

    prepare();
    dib.header.biBitCount = 0;
    dib.header.biWidth = dib.header.biHeight = 0;
    w16_line("info");
    w16_dec("rows", GetDIBits(hdc, bitmap, 0, 0, NULL, (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS));
    w16_dec("width", dib.header.biWidth);
    w16_dec("height", dib.header.biHeight);
    w16_dec("planes", dib.header.biPlanes);
    w16_flush();
    DeleteObject(bitmap);
}

static void own_bits(HDC hdc)
{
    static const BYTE first[4] = {0xF0, 0x55, 0x0F, 0xAA};
    static const BYTE next[4] = {0x81, 0, 0x7E, 0};
    HBITMAP bitmap = CreateBitmap(8, 2, 1, 1, first);
    HBITMAP loose;
    BITMAP bm;
    int index;

    for (index = 0; index < 8; index++) {
        bits[index] = 0xEE;
    }
    w16_line("bits");
    w16_dec("got", GetBitmapBits(bitmap, 4L, bits));
    w16_hex("a", bits[0], 2);
    w16_hex("c", bits[2], 2);
    bits[3] = 0xEE;
    w16_dec("set", SetBitmapBits(bitmap, 4L, next));
    w16_dec("part", GetBitmapBits(bitmap, 3L, bits));
    w16_hex("a2", bits[0], 2);
    w16_hex("c2", bits[2], 2);
    w16_hex("kept", bits[3], 2);
    w16_dec("more", GetBitmapBits(bitmap, 8L, bits));
    w16_dec("none", GetBitmapBits(NULL, 4L, bits));
    w16_flush();
    DeleteObject(bitmap);

    loose = CreateDiscardableBitmap(hdc, 9, 5);
    w16_line("discardable");
    w16_dec("made", loose != NULL);
    w16_dec("size", GetObject(loose, sizeof(bm), &bm));
    w16_dec("width", bm.bmWidth);
    w16_dec("height", bm.bmHeight);
    w16_dec("deleted", DeleteObject(loose));
    w16_flush();
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HDC other = CreateCompatibleDC(screen);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 100, 40);
    HBITMAP was = SelectObject(hdc, bitmap);

    PatBlt(hdc, 0, 0, 100, 40, WHITENESS);
    prepare();
    stretched(hdc);
    set_and_read(hdc, other);
    prepare();
    dib.header.biSize = 7;
    w16_line("bad");
    w16_dec("stretch", StretchDIBits(hdc, 0, 0, WIDTH, HEIGHT, 0, 0, WIDTH, HEIGHT, rows,
                                     (BITMAPINFO FAR *) &dib, DIB_RGB_COLORS, SRCCOPY));
    w16_flush();
    own_bits(hdc);

    SelectObject(hdc, was);
    DeleteObject(bitmap);
    DeleteDC(other);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
