/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Copies out of a DC whose mapping scales it and turns it round. First one as
 * it is made to draw an icon from a picture: half an inch in
 * hundredths of a millimetre, counted up from the bottom, comes to its own 48
 * pixels, each in its place. Then, for the mappings Q119MAP.C draws in, what a
 * rectangle in logical units gives is what the pixels under it give a DC of
 * MM_TEXT. Last, two DCs of one mapping, as a program has that draws beside
 * the screen. It reports through its exit status (ADR-029).
 */

#include "app_checks.h"

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    long cx;
    long cy;
} SIZE;

__declspec(dllimport) void __stdcall ExitProcess(unsigned int uExitCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall StretchBlt(void *hdcDest, int nXOriginDest, int nYOriginDest,
                                               int nWidthDest, int nHeightDest, void *hdcSrc,
                                               int nXOriginSrc, int nYOriginSrc, int nWidthSrc,
                                               int nHeightSrc, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long crColor);
__declspec(dllimport) int __stdcall SetMapMode(void *hdc, int fnMapMode);
__declspec(dllimport) int __stdcall SetWindowOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetWindowExtEx(void *hdc, int nXExtent, int nYExtent,
                                                   SIZE *lpSize);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetViewportExtEx(void *hdc, int nXExtent, int nYExtent,
                                                     SIZE *lpSize);
__declspec(dllimport) int __stdcall LPtoDP(void *hdc, POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall DPtoLP(void *hdc, POINT *lpPoints, int nCount);

#define MM_TEXT 1
#define MM_ANISOTROPIC 8
#define SRCCOPY 0x00CC0020UL
#define WHITENESS 0x00FF0062UL
#define WHITE 0x00FFFFFFUL

#define SIDE 48
#define BOARD_SIDE 64
#define HALF_INCH 1270

typedef struct
{
    int window;
    int viewport_x;
    int viewport_y;
    int origin_x;
    int origin_y;
} Mapping;

static const Mapping mappings[] = {
    {1, 1, 1, 0, 0},     {10, 15, 15, 1, 1},    {10, 15, -15, 1, 46},
    {100, 9, -7, 2, 40}, {10, -15, 15, 46, 1},
};

#define MAPPING_COUNT ((int) (sizeof(mappings) / sizeof(mappings[0])))
#define UPSIDE_DOWN 2

static void *picture;
static void *board;
static void *other;

static unsigned long color_of(int x, int y)
{
    return ((unsigned long) (5 * x + 3)) | ((unsigned long) (5 * y + 1) << 8) |
           ((unsigned long) ((x * y) & 0xFF) << 16);
}

static void *memory_dc(void *screen, int side)
{
    void *dc = CreateCompatibleDC(screen);

    (void) SelectObject(dc, CreateCompatibleBitmap(screen, side, side));

    return dc;
}

static int map(void *dc, const Mapping *mapping)
{
    return SetMapMode(dc, MM_ANISOTROPIC) != 0 && SetWindowOrgEx(dc, 0, 0, 0) != 0 &&
           SetWindowExtEx(dc, mapping->window, mapping->window, 0) != 0 &&
           SetViewportOrgEx(dc, mapping->origin_x, mapping->origin_y, 0) != 0 &&
           SetViewportExtEx(dc, mapping->viewport_x, mapping->viewport_y, 0) != 0;
}

static void unmap(void *dc)
{
    (void) SetMapMode(dc, MM_TEXT);
    (void) SetWindowOrgEx(dc, 0, 0, 0);
    (void) SetViewportOrgEx(dc, 0, 0, 0);
}

/* The calls that draw an icon from a picture, with the numbers they are made with. */
static int draw_picture(void)
{
    static const Mapping himetric = {HALF_INCH, SIDE, -SIDE, 0, SIDE};
    int good = map(picture, &himetric);
    int x;
    int y;

    (void) PatBlt(board, 0, 0, BOARD_SIDE, BOARD_SIDE, WHITENESS);
    good = good && StretchBlt(board, 4, 5, SIDE, SIDE, picture, 0, HALF_INCH - 1, HALF_INCH,
                              -HALF_INCH, SRCCOPY) != 0;
    unmap(picture);
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            good = good && GetPixel(board, 4 + x, 5 + y) == color_of(x, y);
        }
    }

    return good && GetPixel(board, 3, 5) == WHITE && GetPixel(board, 4, 5 + SIDE) == WHITE;
}

static int same_pixels(void)
{
    int same = 1;
    int drawn = 0;
    int x;
    int y;

    for (y = 0; y < BOARD_SIDE; y++) {
        for (x = 0; x < BOARD_SIDE; x++) {
            unsigned long color = GetPixel(board, x, y);

            same = same && color == GetPixel(other, x, y);
            drawn += color != WHITE ? 1 : 0;
        }
    }

    return same && drawn != 0;
}

/* The pixels from 6, 9 to 32, 28 or as near them as the mapping's units come. */
static int copy_from(const Mapping *mapping)
{
    POINT ends[2] = {{6, 9}, {32, 28}};
    POINT pixels[2];
    int good = map(picture, mapping) && DPtoLP(picture, ends, 2) != 0;

    pixels[0] = ends[0];
    pixels[1] = ends[1];
    good = good && LPtoDP(picture, pixels, 2) != 0;
    (void) PatBlt(board, 0, 0, BOARD_SIDE, BOARD_SIDE, WHITENESS);
    (void) PatBlt(other, 0, 0, BOARD_SIDE, BOARD_SIDE, WHITENESS);
    good = good && StretchBlt(board, 3, 2, 40, 13, picture, ends[0].x, ends[0].y,
                              ends[1].x - ends[0].x, ends[1].y - ends[0].y, SRCCOPY) != 0;
    unmap(picture);
    good = good && StretchBlt(other, 3, 2, 40, 13, picture, pixels[0].x, pixels[0].y,
                              pixels[1].x - pixels[0].x, pixels[1].y - pixels[0].y, SRCCOPY) != 0;

    return good && same_pixels();
}

/* What one DC has goes to the same place of the other, rows counted up in both. */
static int copy_across(void)
{
    POINT ends[2] = {{6, 9}, {32, 28}};
    int good = map(picture, &mappings[UPSIDE_DOWN]) && map(board, &mappings[UPSIDE_DOWN]) &&
               DPtoLP(picture, ends, 2) != 0;
    int x;
    int y;

    unmap(board);
    (void) PatBlt(board, 0, 0, BOARD_SIDE, BOARD_SIDE, WHITENESS);
    good = good && map(board, &mappings[UPSIDE_DOWN]);
    good = good && BitBlt(board, ends[0].x, ends[1].y, ends[1].x - ends[0].x,
                          ends[0].y - ends[1].y, picture, ends[0].x, ends[1].y, SRCCOPY) != 0;
    (void) LPtoDP(board, ends, 2);
    unmap(picture);
    unmap(board);
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            int inside = x >= ends[0].x && x < ends[1].x && y >= ends[0].y && y < ends[1].y;

            good = good && GetPixel(board, x, y) == (inside ? color_of(x, y) : WHITE);
        }
    }

    return good;
}

void mainCRTStartup(void)
{
    void *screen = GetDC(0);
    unsigned long checks = 0;
    int good = 1;
    int index;
    int x;
    int y;

    picture = memory_dc(screen, SIDE);
    board = memory_dc(screen, BOARD_SIDE);
    other = memory_dc(screen, BOARD_SIDE);
    (void) ReleaseDC(0, screen);
    for (y = 0; y < SIDE; y++) {
        for (x = 0; x < SIDE; x++) {
            (void) SetPixel(picture, x, y, color_of(x, y));
        }
    }

    if (draw_picture()) {
        checks |= APP_GUI_MAPPED_COPY_PICTURE;
    }
    for (index = 0; index < MAPPING_COUNT; index++) {
        good = good && copy_from(&mappings[index]);
    }
    if (good) {
        checks |= APP_GUI_MAPPED_COPY_SOURCE;
    }
    if (copy_across()) {
        checks |= APP_GUI_MAPPED_COPY_ACROSS;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
