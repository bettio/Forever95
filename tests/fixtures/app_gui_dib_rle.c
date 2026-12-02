/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Compressed DIBs, as Paint's tool strip is one (BI_RLE4): an RLE8 picture
 * set into a bitmap with SetDIBits and an RLE4 one drawn with StretchDIBits,
 * each read back pixel by pixel; CreateDIBSection refuses either, as it
 * keeps no compressed bits. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long biSize;
    long biWidth;
    long biHeight;
    unsigned short biPlanes;
    unsigned short biBitCount;
    unsigned long biCompression;
    unsigned long biSizeImage;
    long biXPelsPerMeter;
    long biYPelsPerMeter;
    unsigned long biClrUsed;
    unsigned long biClrImportant;
    unsigned char colors[16][4];
} INFO;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) int __stdcall SetDIBits(void *hdc, void *hbmp, unsigned int uStartScan,
                                              unsigned int cScanLines, const void *lpvBits,
                                              const void *lpbmi, unsigned int fuColorUse);
__declspec(dllimport) int __stdcall StretchDIBits(void *hdc, int x, int y, int cx, int cy,
                                                  int sx, int sy, int scx, int scy,
                                                  const void *lpBits, const void *lpbmi,
                                                  unsigned int iUsage, unsigned long rop);
__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const void *pbmi,
                                                       unsigned int usage, void **ppvBits,
                                                       void *hSection, unsigned long offset);

#define BI_RLE8 1UL
#define BI_RLE4 2UL
#define SRCCOPY 0x00CC0020UL
#define RED 0x0000FFUL
#define GREEN 0x00FF00UL
#define BLUE 0xFF0000UL
#define WHITE 0xFFFFFFUL
#define BLACK 0x000000UL

/* Black, red, green, blue, white: indexes 0 to 4, as blue, green, red. */
static const unsigned char palette[5][3] = {
    {0, 0, 0}, {0, 0, 255}, {0, 255, 0}, {255, 0, 0}, {255, 255, 255},
};

static void header(INFO *info, unsigned long compression, unsigned short bits,
                   unsigned long size)
{
    info->biSize = 40;
    info->biWidth = 4;
    info->biHeight = 2;
    info->biPlanes = 1;
    info->biBitCount = bits;
    info->biCompression = compression;
    info->biSizeImage = size;
    info->biXPelsPerMeter = 0;
    info->biYPelsPerMeter = 0;
    info->biClrUsed = 5;
    info->biClrImportant = 0;
    for (int index = 0; index < 5; index++) {
        info->colors[index][0] = palette[index][0];
        info->colors[index][1] = palette[index][1];
        info->colors[index][2] = palette[index][2];
        info->colors[index][3] = 0;
    }
}

/*
 * 4 by 2, bottom row first: a run of three reds then a green by itself; an
 * end of line; blue, white, blue given one by one, padded; end of bitmap.
 */
static const unsigned char rle8[] = {3, 1, 1, 2, 0, 0, 0, 3, 3, 4, 3, 0, 0, 1};
/* The same picture in nibbles: a run of three alternating red and red, a run of one green. */
static const unsigned char rle4[] = {3, 0x11, 1, 0x20, 0, 0, 0, 3, 0x34, 0x30, 0, 1};

/* Bottom row red, red, red, green; top row blue, white, blue, and black left unset. */
static int picture_is(void *dc)
{
    return GetPixel(dc, 0, 1) == RED && GetPixel(dc, 2, 1) == RED && GetPixel(dc, 3, 1) == GREEN &&
           GetPixel(dc, 0, 0) == BLUE && GetPixel(dc, 1, 0) == WHITE && GetPixel(dc, 2, 0) == BLUE &&
           GetPixel(dc, 3, 0) == BLACK;
}

void mainCRTStartup(void)
{
    static INFO eight;
    static INFO four;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 4, 2);
    void *old = SelectObject(dc, bitmap);
    void *bits = (void *) 1;
    unsigned long checks = 0;

    header(&eight, BI_RLE8, 8, sizeof(rle8));
    header(&four, BI_RLE4, 4, sizeof(rle4));
    (void) SelectObject(dc, old);
    if (SetDIBits(dc, bitmap, 0, 2, rle8, &eight, 0) == 2) {
        (void) SelectObject(dc, bitmap);
        if (picture_is(dc)) {
            checks |= APP_GUI_RLE_SET_DIBITS;
        }
    }
    (void) SelectObject(dc, bitmap);
    if (StretchDIBits(dc, 0, 0, 4, 2, 0, 0, 4, 2, rle4, &four, 0, SRCCOPY) != 0 && picture_is(dc)) {
        checks |= APP_GUI_RLE_STRETCH;
    }
    if (CreateDIBSection(screen, &four, 0, &bits, 0, 0) == 0 &&
        CreateDIBSection(screen, &eight, 0, &bits, 0, 0) == 0) {
        checks |= APP_GUI_RLE_NO_SECTION;
    }
    (void) SelectObject(dc, old);
    (void) DeleteObject(bitmap);
    (void) DeleteDC(dc);
    (void) ReleaseDC(0, screen);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
