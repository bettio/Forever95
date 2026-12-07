/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A solid brush on a monochrome bitmap is a pattern of black and white, as
 * Windows 95 realizes it there (Paint's black-and-white colour box, run 12's
 * PA35; Q100GSHP's red and blue): (I + 1) / 4 of its 64 cells white, I the
 * colour's grey, in the ordered dither's order, a quarter and three quarters
 * on the diagonals. FillRect, PatBlt and a rectangle's inside lay the same
 * cells, from the bitmap's corner. It reports what it found in its exit
 * status (ADR-029).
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
} BITMAPINFOHEADER;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const void *pbmi,
                                                      unsigned int iUsage, void **ppvBits,
                                                      void *hSection, unsigned long dwOffset);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) void *__stdcall GetStockObject(int i);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int x, int y, int w, int h,
                                           unsigned long rop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int left, int top, int right,
                                              int bottom);

#define DIB_RGB_COLORS 0U
#define PATCOPY 0x00F00021UL
#define NULL_PEN 8
#define WHITE 0x00FFFFFFUL
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define SIDE 8

static unsigned long checks;
static void *memory;

/* Paint's black-and-white colour box: its 28 greys, and the white cells PA35 showed for each. */
static const unsigned char greys[28][2] = {
    {0, 0},    {9, 2},    {18, 4},   {27, 7},   {37, 9},   {46, 11},  {55, 14},
    {63, 16},  {73, 18},  {82, 20},  {92, 23},  {101, 25}, {110, 27}, {119, 30},
    {255, 64}, {250, 62}, {242, 60}, {212, 53}, {201, 50}, {191, 48}, {182, 45},
    {159, 40}, {128, 32}, {173, 43}, {164, 41}, {155, 39}, {146, 36}, {137, 34},
};

static int lit(int x, int y)
{
    return GetPixel(memory, x, y) == WHITE;
}

static unsigned long white_cells(void)
{
    unsigned long count = 0;

    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            count += lit(x, y) ? 1U : 0U;
        }
    }

    return count;
}

/* Whether every cell is lit as @p white says. */
static int laid_as(int (*white)(int x, int y))
{
    for (int y = 0; y < SIDE; y++) {
        for (int x = 0; x < SIDE; x++) {
            if (lit(x, y) != white(x, y)) {
                return 0;
            }
        }
    }

    return 1;
}

/* The seven cells the ordered dither lights first. */
static int first_seven(int x, int y)
{
    return (x == 0 && y == 0) || (x == 4 && y == 4) || (x == 4 && y == 0) || (x == 0 && y == 4) ||
           (x == 2 && y == 2) || (x == 6 && y == 6) || (x == 6 && y == 2);
}

static int quarter(int x, int y)
{
    return (x + 2 * y) % 4 == 0;
}

static int half(int x, int y)
{
    return (x + y) % 2 == 0;
}

static void fill(unsigned long color)
{
    RECT whole = {0, 0, SIDE, SIDE};
    void *brush = CreateSolidBrush(color);

    FillRect(memory, &whole, brush);
    DeleteObject(brush);
}

static void check_levels(void)
{
    int right = 1;

    for (unsigned int index = 0; index < sizeof(greys) / sizeof(greys[0]); index++) {
        fill(RGB(greys[index][0], greys[index][0], greys[index][0]));
        right = right && white_cells() == greys[index][1];
    }
    if (right) {
        checks |= APP_GUI_MONO_BRUSH_LEVELS;
    }
}

static void check_fill_rect(void)
{
    fill(RGB(27, 27, 27));
    if (laid_as(first_seven)) {
        checks |= APP_GUI_MONO_BRUSH_FILL_RECT;
    }
}

static void check_patblt(void)
{
    void *brush = CreateSolidBrush(RGB(0xFF, 0, 0));
    void *kept = SelectObject(memory, brush);

    PatBlt(memory, 0, 0, SIDE, SIDE, PATCOPY);
    if (laid_as(quarter)) {
        checks |= APP_GUI_MONO_BRUSH_PATBLT;
    }
    SelectObject(memory, kept);
    DeleteObject(brush);
}

static void check_shape(void)
{
    void *brush = CreateSolidBrush(RGB(128, 128, 128));
    void *kept_brush = SelectObject(memory, brush);
    void *kept_pen = SelectObject(memory, GetStockObject(NULL_PEN));

    fill(RGB(0, 0, 0));
    Rectangle(memory, -1, -1, SIDE + 2, SIDE + 2);
    if (laid_as(half)) {
        checks |= APP_GUI_MONO_BRUSH_SHAPE;
    }
    SelectObject(memory, kept_pen);
    SelectObject(memory, kept_brush);
    DeleteObject(brush);
}

void mainCRTStartup(void)
{
    static const struct
    {
        BITMAPINFOHEADER header;
        unsigned long colors[2];
    } mono = {{40, SIDE, SIDE, 1, 1, 0, 0, 0, 0, 2, 0}, {0x000000UL, 0xFFFFFFUL}};
    void *screen = GetDC(0);
    void *bits = 0;
    void *section;
    void *kept;

    memory = CreateCompatibleDC(screen);
    section = CreateDIBSection(memory, &mono, DIB_RGB_COLORS, &bits, 0, 0);
    if (memory != 0 && section != 0) {
        kept = SelectObject(memory, section);
        check_levels();
        check_fill_rect();
        check_patblt();
        check_shape();
        SelectObject(memory, kept);
    }
    DeleteDC(memory);
    DeleteObject(section);
    ReleaseDC(0, screen);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
