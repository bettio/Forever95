/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A metafile's records played, for metafiles that other programs made: each
 * kind of record is put together by hand here, as a file has it, played into
 * one bitmap, and the calls it stands for made on another. The two have to be
 * the same to the last pixel, and to have something in them. It reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int cx, int cy);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteObject(void *ho);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *h);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int x, int y, int w, int h, unsigned long rop);
__declspec(dllimport) long __stdcall GetBitmapBits(void *hbit, long cb, void *lpvBits);
__declspec(dllimport) void *__stdcall SetMetaFileBitsEx(unsigned int cbBuffer, const void *lpData);
__declspec(dllimport) int __stdcall PlayMetaFile(void *hdc, void *hmf);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) void *__stdcall CreatePen(int iStyle, int cWidth, unsigned long color);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long color);
__declspec(dllimport) void *__stdcall CreateDIBPatternBrushPt(const void *lpPackedDIB,
                                                              unsigned int iUsage);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int x, int y, POINT *lppt);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int x, int y);
__declspec(dllimport) int __stdcall SetROP2(void *hdc, int rop2);
__declspec(dllimport) int __stdcall SetPolyFillMode(void *hdc, int mode);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int x, int y,
                                                       unsigned long color);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int left, int top, int right, int bottom);
__declspec(dllimport) int __stdcall Ellipse(void *hdc, int left, int top, int right, int bottom);
__declspec(dllimport) int __stdcall RoundRect(void *hdc, int left, int top, int right, int bottom,
                                              int width, int height);
__declspec(dllimport) int __stdcall Arc(void *hdc, int x1, int y1, int x2, int y2, int x3, int y3,
                                        int x4, int y4);
__declspec(dllimport) int __stdcall Pie(void *hdc, int left, int top, int right, int bottom,
                                        int xr1, int yr1, int xr2, int yr2);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *apt, int cpt);
__declspec(dllimport) int __stdcall Polyline(void *hdc, const POINT *apt, int cpt);
__declspec(dllimport) int __stdcall PolyPolygon(void *hdc, const POINT *apt, const int *asz,
                                                int csz);
__declspec(dllimport) int __stdcall ExtFloodFill(void *hdc, int x, int y, unsigned long color,
                                                 unsigned int type);
__declspec(dllimport) int __stdcall OffsetWindowOrgEx(void *hdc, int x, int y, POINT *lppt);
__declspec(dllimport) int __stdcall OffsetViewportOrgEx(void *hdc, int x, int y, POINT *lppt);
__declspec(dllimport) int __stdcall StretchDIBits(void *hdc, int xDest, int yDest, int DestWidth,
                                                  int DestHeight, int xSrc, int ySrc, int SrcWidth,
                                                  int SrcHeight, const void *lpBits,
                                                  const void *lpbmi, unsigned int iUsage,
                                                  unsigned long rop);
__declspec(dllimport) int __stdcall SetDIBitsToDevice(void *hdc, int xDest, int yDest,
                                                      unsigned long w, unsigned long h, int xSrc,
                                                      int ySrc, unsigned int StartScan,
                                                      unsigned int cLines, const void *lpvBits,
                                                      const void *lpbmi, unsigned int ColorUse);

#define SIDE 96
#define WHITENESS 0x00FF0062UL
#define SRCCOPY 0x00CC0020UL
#define ALTERNATE 1
#define WINDING 2
#define R2_COPYPEN 13
#define R2_XORPEN 7
#define HEADER_WORDS 9
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL
#define GREEN 0x0000C000UL

static unsigned short words[2048];
static unsigned long used;
static unsigned long played[SIDE * SIDE];
static unsigned long called[SIDE * SIDE];
static void *player;
static void *caller;
static void *player_bitmap;
static void *caller_bitmap;

/* A picture of 8 by 8 in 16 colours, as a record and a brush have one: header, table, bits. */
static struct
{
    unsigned long size;
    long width;
    long height;
    unsigned short planes;
    unsigned short bits;
    unsigned long rest[6];
    unsigned long table[16];
    unsigned char pixels[4 * 8];
} picture;

static void record(unsigned short function, const int *parameters, int count)
{
    words[used] = (unsigned short) (3 + count);
    words[used + 1] = 0;
    words[used + 2] = function;
    for (int index = 0; index < count; index++) {
        words[used + 3 + index] = (unsigned short) parameters[index];
    }
    used += 3 + (unsigned long) count;
}

#define RECORD(function, ...)                                                                      \
    do {                                                                                           \
        static const int parameters[] = {__VA_ARGS__};                                             \
        record(function, parameters, (int) (sizeof(parameters) / sizeof(parameters[0])));          \
    } while (0)

/* The last record made longer by the picture. */
static void with_picture(unsigned long begun)
{
    const unsigned short *from = (const unsigned short *) &picture;

    for (unsigned long index = 0; index < sizeof(picture) / 2; index++) {
        words[used++] = from[index];
    }
    words[begun] = (unsigned short) (used - begun);
}

static void begin(void)
{
    used = HEADER_WORDS;
}

/* The records so far played, and the caller's bitmap to be as the player's, and neither empty. */
static int same(void)
{
    static const unsigned short end[3] = {3, 0, 0};
    unsigned long marked = 0;
    void *metafile;
    int all = 1;

    for (int index = 0; index < 3; index++) {
        words[used++] = end[index];
    }
    words[0] = 1;
    words[1] = HEADER_WORDS;
    words[2] = 0x300;
    words[3] = (unsigned short) used;
    words[4] = 0;
    words[5] = 8;
    words[6] = 200;
    words[7] = 0;
    words[8] = 0;
    PatBlt(player, 0, 0, SIDE, SIDE, WHITENESS);
    metafile = SetMetaFileBitsEx(2 * used, words);
    SaveDC(player);
    PlayMetaFile(player, metafile);
    RestoreDC(player, -1);
    DeleteMetaFile(metafile);
    GetBitmapBits(player_bitmap, sizeof(played), played);
    GetBitmapBits(caller_bitmap, sizeof(called), called);
    for (int index = 0; index < SIDE * SIDE; index++) {
        all = all && played[index] == called[index];
        marked += (called[index] & 0xFFFFFFUL) != 0xFFFFFFUL ? 1U : 0U;
    }
    PatBlt(caller, 0, 0, SIDE, SIDE, WHITENESS);

    return all && marked > 20;
}

static int lines(void)
{
    static const POINT bent[4] = {{5, 80}, {30, 50}, {60, 90}, {90, 40}};

    begin();
    RECORD(0x0214, 10, 5);
    RECORD(0x0213, 40, 88);
    RECORD(0x0104, R2_XORPEN);
    RECORD(0x0213, 12, 20);
    RECORD(0x0104, R2_COPYPEN);
    RECORD(0x0325, 4, 5, 80, 30, 50, 60, 90, 90, 40);
    RECORD(0x041F, 0x00FF, 0x0000, 3, 4);
    MoveToEx(caller, 5, 10, 0);
    LineTo(caller, 88, 40);
    SetROP2(caller, R2_XORPEN);
    LineTo(caller, 20, 12);
    SetROP2(caller, R2_COPYPEN);
    Polyline(caller, bent, 4);
    SetPixel(caller, 4, 3, RED);

    return same();
}

static int shapes(void)
{
    void *pen = CreatePen(0, 3, BLUE);
    void *brush = CreateSolidBrush(GREEN);
    void *old_pen;
    void *old_brush;

    begin();
    RECORD(0x02FA, 0, 3, 0, 0x0000, 0x00FF);
    RECORD(0x02FC, 0, 0xC000, 0x0000, 0);
    RECORD(0x012D, 0);
    RECORD(0x012D, 1);
    RECORD(0x041B, 30, 40, 4, 5);
    RECORD(0x0418, 33, 90, 6, 48);
    RECORD(0x061C, 8, 12, 60, 42, 36, 4);
    RECORD(0x0817, 70, 50, 38, 92, 66, 88, 36, 50);
    RECORD(0x081A, 90, 8, 70, 60, 92, 60, 64, 6);
    old_pen = SelectObject(caller, pen);
    old_brush = SelectObject(caller, brush);
    Rectangle(caller, 5, 4, 40, 30);
    Ellipse(caller, 48, 6, 90, 33);
    RoundRect(caller, 4, 36, 42, 60, 12, 8);
    Arc(caller, 50, 36, 88, 66, 92, 38, 50, 70);
    Pie(caller, 6, 64, 60, 92, 60, 70, 8, 90);
    SelectObject(caller, old_pen);
    SelectObject(caller, old_brush);
    DeleteObject(pen);
    DeleteObject(brush);

    return same();
}

static int polygons(void)
{
    static const POINT star[5] = {{45, 4}, {70, 80}, {6, 32}, {84, 32}, {20, 80}};
    static const POINT ring[7] = {{50, 50}, {90, 50}, {90, 90}, {50, 90}, {60, 60}, {80, 60}, {70, 84}};
    static const int counts[2] = {4, 3};
    void *brush = CreateSolidBrush(GREEN);
    void *old;

    begin();
    RECORD(0x02FC, 0, 0xC000, 0x0000, 0);
    RECORD(0x012D, 0);
    RECORD(0x0106, WINDING);
    RECORD(0x0324, 5, 45, 4, 70, 80, 6, 32, 84, 32, 20, 80);
    RECORD(0x0106, ALTERNATE);
    RECORD(0x0538, 2, 4, 3, 50, 50, 90, 50, 90, 90, 50, 90, 60, 60, 80, 60, 70, 84);
    old = SelectObject(caller, brush);
    SetPolyFillMode(caller, WINDING);
    Polygon(caller, star, 5);
    SetPolyFillMode(caller, ALTERNATE);
    PolyPolygon(caller, ring, counts, 2);
    SelectObject(caller, old);
    DeleteObject(brush);

    return same();
}

static int moved(void)
{
    begin();
    RECORD(0x020F, -10, -20);
    RECORD(0x0211, 5, 8);
    RECORD(0x041B, 30, 40, 4, 5);
    SaveDC(caller);
    OffsetWindowOrgEx(caller, -20, -10, 0);
    OffsetViewportOrgEx(caller, 8, 5, 0);
    Rectangle(caller, 5, 4, 40, 30);
    RestoreDC(caller, -1);

    return same();
}

static int pictures(void)
{
    unsigned long begun;

    begin();
    begun = used;
    RECORD(0x0F43, 0x0020, 0x00CC, 0, 3, 6, 1, 2, 40, 60, 5, 4);
    with_picture(begun);
    begun = used;
    RECORD(0x0D33, 0, 4, 0, 0, 0, 4, 8, 60, 70);
    with_picture(begun);
    StretchDIBits(caller, 4, 5, 60, 40, 2, 1, 6, 3, picture.pixels, &picture, 0, SRCCOPY);
    SetDIBitsToDevice(caller, 70, 60, 8, 4, 0, 0, 0, 4, picture.pixels, &picture, 0);

    return same();
}

static int floods(void)
{
    void *brush = CreateSolidBrush(GREEN);
    void *old;

    begin();
    RECORD(0x02FC, 0, 0xC000, 0x0000, 0);
    RECORD(0x041B, 40, 40, 10, 10);
    RECORD(0x012D, 0);
    RECORD(0x0419, 0x0000, 0x0000, 20, 20);
    RECORD(0x0548, 1, 0xFFFF, 0x00FF, 60, 60);
    Rectangle(caller, 10, 10, 40, 40);
    old = SelectObject(caller, brush);
    ExtFloodFill(caller, 20, 20, 0, 0);
    ExtFloodFill(caller, 60, 60, 0xFFFFFFUL, 1);
    SelectObject(caller, old);
    DeleteObject(brush);

    return same();
}

/*
 * A brush with a picture, after a region, which is not made here: the brush
 * is still the second object, and a brush after it the third.
 */
static int objects(void)
{
    void *brush = CreateDIBPatternBrushPt(&picture, 0);
    void *solid = CreateSolidBrush(BLUE);
    unsigned long begun;
    void *old;

    begin();
    RECORD(0x06FF, 0, 6, 0, 0, 0, 0, 0, 0, 0, 10, 10);
    begun = used;
    RECORD(0x0142, 5, 0);
    with_picture(begun);
    RECORD(0x02FC, 0, 0x0000, 0x00FF, 0);
    RECORD(0x012D, 1);
    RECORD(0x041B, 40, 40, 4, 4);
    RECORD(0x012D, 2);
    RECORD(0x041B, 90, 90, 50, 50);
    old = SelectObject(caller, brush);
    Rectangle(caller, 4, 4, 40, 40);
    SelectObject(caller, solid);
    Rectangle(caller, 50, 50, 90, 90);
    SelectObject(caller, old);
    DeleteObject(brush);
    DeleteObject(solid);

    return same();
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;
    void *screen = GetDC(0);
    void *old[2];

    picture.size = 40;
    picture.width = 8;
    picture.height = 8;
    picture.planes = 1;
    picture.bits = 4;
    for (unsigned long index = 0; index < 16; index++) {
        picture.table[index] = index * 0x0B1507UL;
    }
    for (unsigned long index = 0; index < sizeof(picture.pixels); index++) {
        picture.pixels[index] = (unsigned char) (index * 37 + 5);
    }
    player = CreateCompatibleDC(screen);
    caller = CreateCompatibleDC(screen);
    player_bitmap = CreateCompatibleBitmap(screen, SIDE, SIDE);
    caller_bitmap = CreateCompatibleBitmap(screen, SIDE, SIDE);
    ReleaseDC(0, screen);
    old[0] = SelectObject(player, player_bitmap);
    old[1] = SelectObject(caller, caller_bitmap);
    PatBlt(caller, 0, 0, SIDE, SIDE, WHITENESS);

    checks |= lines() ? APP_GUI_METAFILE_PLAY_LINES : 0U;
    checks |= shapes() ? APP_GUI_METAFILE_PLAY_SHAPES : 0U;
    checks |= polygons() ? APP_GUI_METAFILE_PLAY_POLYGONS : 0U;
    checks |= moved() ? APP_GUI_METAFILE_PLAY_MOVED : 0U;
    checks |= pictures() ? APP_GUI_METAFILE_PLAY_PICTURES : 0U;
    checks |= floods() ? APP_GUI_METAFILE_PLAY_FLOODS : 0U;
    checks |= objects() ? APP_GUI_METAFILE_PLAY_OBJECTS : 0U;

    SelectObject(player, old[0]);
    SelectObject(caller, old[1]);
    DeleteObject(player_bitmap);
    DeleteObject(caller_bitmap);
    DeleteDC(player);
    DeleteDC(caller);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
