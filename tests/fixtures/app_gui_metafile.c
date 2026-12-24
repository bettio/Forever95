/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Metafiles in memory (ADR-250), as MFC30 makes one when Paint copies: the
 * calls a metafile DC records, the records as EnumMetaFile hands them out,
 * and the pixels PlayMetaFile, a copy and a single record draw. Its layout
 * and answers are PROVISIONAL until Q100GDI. It reports through its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateHatchBrush(int fnStyle, unsigned long clrref);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y, unsigned long crColor);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall StretchBlt(void *hdcDest, int nXOriginDest, int nYOriginDest,
                                               int nWidthDest, int nHeightDest, void *hdcSrc,
                                               int nXOriginSrc, int nYOriginSrc, int nWidthSrc,
                                               int nHeightSrc, unsigned long dwRop);
__declspec(dllimport) int __stdcall SetMapMode(void *hdc, int fnMapMode);
__declspec(dllimport) int __stdcall SetWindowExtEx(void *hdc, int nXExtent, int nYExtent,
                                                   SIZE *lpSize);
__declspec(dllimport) int __stdcall SetWindowOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetViewportExtEx(void *hdc, int nXExtent, int nYExtent,
                                                     SIZE *lpSize);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) void *__stdcall CloseMetaFile(void *hdc);
__declspec(dllimport) void *__stdcall CopyMetaFileA(void *hmfSrc, const char *lpszFile);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) int __stdcall PlayMetaFile(void *hdc, void *hmf);
__declspec(dllimport) int __stdcall EnumMetaFile(void *hdc, void *hmf, void *lpMetaFunc,
                                                 long lParam);
__declspec(dllimport) int __stdcall PlayMetaFileRecord(void *hdc, void *lpHandletable,
                                                       const void *lpMetaRecord,
                                                       unsigned int nHandles);

#define MM_ANISOTROPIC 8
#define OBJ_METADC 4
#define OBJ_METAFILE 9
#define BLACKNESS 0x00000042UL
#define WHITENESS 0x00FF0062UL
#define SRCCOPY 0x00CC0020UL
#define PATCOPY 0x00F00021UL
#define PS_SOLID 0
#define HS_HORIZONTAL 0
#define PALETTEINDEX(i) (0x01000000UL | (unsigned long) (i))
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define RED RGB(0xFF, 0, 0)
#define GREEN RGB(0, 0xFF, 0)
#define BLUE RGB(0, 0, 0xFF)
#define WHITE RGB(0xFF, 0xFF, 0xFF)
#define BLACK RGB(0, 0, 0)
/* Entry 2 of the default palette. */
#define DARK_GREEN RGB(0, 0x80, 0)

/* The records the metafile below holds, in order, and their sizes in words. */
#define META_SETMAPMODE 0x0103
#define META_SETWINDOWEXT 0x020C
#define META_SETWINDOWORG 0x020B
#define META_SETVIEWPORTEXT 0x020E
#define META_SETVIEWPORTORG 0x020D
#define META_PATBLT 0x061D
#define META_DIBSTRETCHBLT 0x0B41
#define META_DIBBITBLT 0x0940
#define META_CREATEPENINDIRECT 0x02FA
#define META_CREATEBRUSHINDIRECT 0x02FC
#define RECORDS 9

static const unsigned short functions[RECORDS] = {
    META_SETMAPMODE, META_SETWINDOWEXT, META_SETWINDOWORG,  META_SETVIEWPORTEXT,
    META_SETVIEWPORTORG, META_PATBLT,   META_DIBSTRETCHBLT, META_DIBBITBLT,
    META_DIBSTRETCHBLT};
/* A 4x2 source as a 24-bit DIB: 20 words of header, two rows of 12 bytes. */
static const unsigned long sizes[RECORDS] = {4, 5, 5, 5, 5, 9, 3 + 10 + 20 + 12, 3 + 8 + 20 + 12,
                                             3 + 10 + 20 + 12};

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;

/* What the enumeration saw. */
static int heard;
static int heard_right = 1;
static int stop_after;
static unsigned short patblt[9 * 2];

static int __stdcall heard_record(void *hdc, void *table, const unsigned short *record, int objects,
                                  long data)
{
    unsigned long words = record[0] | ((unsigned long) record[1] << 16);

    (void) hdc;
    (void) table;
    if (heard >= RECORDS || record[2] != functions[heard] || words != sizes[heard] ||
        objects != 0 || data != 77) {
        heard_right = 0;
    }
    if (heard < RECORDS && record[2] == META_PATBLT) {
        for (unsigned int index = 0; index < 9; index++) {
            patblt[index] = record[index];
        }
    }
    heard++;

    return stop_after == 0 || heard < stop_after;
}

/* A 16x16 memory DC, white, for a metafile to be played into. */
static void *canvas_open(void **bitmap_out)
{
    void *canvas;

    CALL(canvas = CreateCompatibleDC(screen));
    CALL(*bitmap_out = CreateCompatibleBitmap(screen, 16, 16));
    SelectObject(canvas, *bitmap_out);
    PatBlt(canvas, 0, 0, 16, 16, WHITENESS);

    return canvas;
}

static void canvas_close(void *canvas, void *bitmap)
{
    DeleteDC(canvas);
    DeleteObject(bitmap);
}

/*
 * What the metafile draws, played into a white canvas: a black PatBlt at
 * (1,1) 3x2, the source, red, green, white and blue on its top row and blue
 * on its second, stretched twice over at (4,4), as it is at (0,12), and the
 * end of its second row at (12,0).
 */
static int drew_it(void *canvas)
{
    return GetPixel(canvas, 1, 1) == BLACK && GetPixel(canvas, 3, 2) == BLACK &&
           GetPixel(canvas, 4, 1) == WHITE && GetPixel(canvas, 4, 4) == RED &&
           GetPixel(canvas, 5, 5) == RED && GetPixel(canvas, 6, 4) == GREEN &&
           GetPixel(canvas, 10, 4) == BLUE && GetPixel(canvas, 11, 7) == BLUE &&
           GetPixel(canvas, 12, 4) == WHITE && GetPixel(canvas, 0, 12) == RED &&
           GetPixel(canvas, 1, 12) == GREEN && GetPixel(canvas, 3, 13) == BLUE &&
           GetPixel(canvas, 4, 12) == WHITE && GetPixel(canvas, 12, 0) == BLACK &&
           GetPixel(canvas, 13, 0) == BLUE && GetPixel(canvas, 14, 0) == WHITE;
}

static void *record_metafile(void)
{
    SIZE size = {1234, 5678};
    POINT point = {1234, 5678};
    void *meta;
    void *source;
    void *source_bitmap;
    int mode;
    int extents;
    int origins;
    int blts;
    int from_window;

    CALL(meta = CreateMetaFileA(0));
    CALL(source = CreateCompatibleDC(screen));
    CALL(source_bitmap = CreateCompatibleBitmap(screen, 4, 2));
    SelectObject(source, source_bitmap);
    SetPixel(source, 0, 0, RED);
    SetPixel(source, 1, 0, GREEN);
    SetPixel(source, 2, 0, WHITE);
    SetPixel(source, 3, 0, BLUE);
    PatBlt(source, 0, 1, 4, 1, BLACKNESS);
    SetPixel(source, 3, 1, BLUE);

    CALL(mode = SetMapMode(meta, MM_ANISOTROPIC));
    CALL(extents = SetWindowExtEx(meta, 16, 8, &size));
    CALL(origins = SetWindowOrgEx(meta, 0, 0, &point));
    extents = extents && SetViewportExtEx(meta, 16, 8, &size);
    origins = origins && SetViewportOrgEx(meta, 0, 0, &point);
    CALL(blts = PatBlt(meta, 1, 1, 3, 2, BLACKNESS));
    CALL(blts = blts && StretchBlt(meta, 4, 4, 8, 4, source, 0, 0, 4, 2, SRCCOPY));
    CALL(blts = blts && BitBlt(meta, 0, 12, 4, 2, source, 0, 0, SRCCOPY));
    /* Part of the source, its second row's last two pixels, black and blue. */
    CALL(blts = blts && StretchBlt(meta, 12, 0, 2, 1, source, 2, 1, 2, 1, SRCCOPY));
    /* A window's DC holds no bitmap to record. */
    CALL(from_window = StretchBlt(meta, 0, 0, 4, 4, screen, 0, 0, 4, 4, SRCCOPY));
    if (meta != 0 && GetObjectType(meta) == OBJ_METADC && mode != 0 && extents && origins &&
        size.cx == 1234 && size.cy == 5678 && point.x == 1234 && point.y == 5678 && blts &&
        !from_window) {
        checks |= APP_GUI_META_RECORDED;
    }
    DeleteDC(source);
    DeleteObject(source_bitmap);

    return meta;
}

static void check_enumerated(void *metafile)
{
    int whole;
    int stopped;

    CALL(whole = EnumMetaFile(0, metafile, (void *) heard_record, 77));
    if (whole && heard == RECORDS && heard_right && patblt[3] == 0x0042 && patblt[4] == 0 &&
        patblt[5] == 2 && patblt[6] == 3 && patblt[7] == 1 && patblt[8] == 1) {
        checks |= APP_GUI_META_ENUMERATED;
    }

    heard = 0;
    stop_after = 2;
    CALL(stopped = EnumMetaFile(0, metafile, (void *) heard_record, 77));
    if (!stopped && heard == 2) {
        checks |= APP_GUI_META_STOPPED;
    }
}

static void check_played(void *metafile)
{
    void *bitmap;
    void *canvas = canvas_open(&bitmap);
    int played;

    CALL(played = PlayMetaFile(canvas, metafile));
    if (played && drew_it(canvas)) {
        checks |= APP_GUI_META_PLAYED;
    }
    canvas_close(canvas, bitmap);
}

/* A copy outlives its original and draws the same. */
static void check_copied(void *metafile)
{
    void *bitmap;
    void *canvas = canvas_open(&bitmap);
    void *copy;
    int deleted;
    int again;
    int played;

    CALL(copy = CopyMetaFileA(metafile, 0));
    CALL(deleted = DeleteMetaFile(metafile));
    CALL(again = DeleteMetaFile(metafile));
    CALL(played = PlayMetaFile(canvas, copy));
    if (copy != 0 && copy != metafile && GetObjectType(copy) == OBJ_METAFILE && deleted &&
        !again && played && drew_it(canvas) && DeleteMetaFile(copy)) {
        checks |= APP_GUI_META_COPIED;
    }
    canvas_close(canvas, bitmap);
}

/* The PatBlt record alone, from the program's own copy of it; a record not known draws nothing. */
static void check_one_record(void)
{
    static const unsigned short unknown[4] = {4, 0, 0x0999, 1};
    void *bitmap;
    void *canvas = canvas_open(&bitmap);
    int played;
    int refused;

    CALL(played = PlayMetaFileRecord(canvas, 0, patblt, 0));
    CALL(refused = PlayMetaFileRecord(canvas, 0, unknown, 0));
    if (played && !refused && GetPixel(canvas, 1, 1) == BLACK && GetPixel(canvas, 4, 1) == WHITE &&
        GetPixel(canvas, 4, 4) == WHITE) {
        checks |= APP_GUI_META_RECORD;
    }
    canvas_close(canvas, bitmap);
}

/*
 * What the four objects of the next metafile are in its records and once their
 * records are played: the COLORREF of each, both times as it was given
 * (Q100META selpen, selbrush), a palette's entry by its number too.
 */
#define OBJECTS 4

static const unsigned long given[OBJECTS] = {RGB(1, 2, 3), RED, RGB(7, 8, 9), PALETTEINDEX(2)};
static unsigned long recorded[OBJECTS];
static unsigned long made[OBJECTS];
static int objects_heard;

static int __stdcall heard_object(void *hdc, void **table, const unsigned short *record,
                                  int objects, long data)
{
    const unsigned short *colour = record[2] == META_CREATEPENINDIRECT     ? record + 6
                                   : record[2] == META_CREATEBRUSHINDIRECT ? record + 4
                                                                           : 0;
    int played = PlayMetaFileRecord(hdc, table, record, objects);

    (void) data;
    if (colour != 0 && objects_heard < OBJECTS) {
        unsigned long description[4] = {0, 0, 0, 0};

        GetObjectA(table[objects_heard], sizeof(description), description);
        recorded[objects_heard] = colour[0] | ((unsigned long) colour[1] << 16);
        /* A LOGPEN has its colour last, a LOGBRUSH after its style. */
        made[objects_heard] = description[colour == record + 6 ? 3 : 1];
        objects_heard++;
    }

    return played;
}

static void check_colours(void)
{
    void *tools[OBJECTS];
    void *bitmap;
    void *canvas = canvas_open(&bitmap);
    void *meta;
    void *metafile;
    int right;
    int index;

    tools[0] = CreatePen(PS_SOLID, 1, given[0]);
    tools[1] = CreateSolidBrush(given[1]);
    tools[2] = CreateHatchBrush(HS_HORIZONTAL, given[2]);
    tools[3] = CreateSolidBrush(given[3]);
    CALL(meta = CreateMetaFileA(0));
    for (index = 0; index < OBJECTS; index++) {
        SelectObject(meta, tools[index]);
        PatBlt(meta, 4 * index, 0, 4, 4, PATCOPY);
    }
    CALL(metafile = CloseMetaFile(meta));
    CALL(right = EnumMetaFile(canvas, metafile, (void *) heard_object, 0));

    right = right && objects_heard == OBJECTS && GetPixel(canvas, 5, 1) == RED &&
            GetPixel(canvas, 13, 1) == DARK_GREEN;
    for (index = 0; index < OBJECTS; index++) {
        right = right && recorded[index] == given[index] && made[index] == given[index];
        DeleteObject(tools[index]);
    }
    if (right) {
        checks |= APP_GUI_META_COLOURS;
    }
    DeleteMetaFile(metafile);
    canvas_close(canvas, bitmap);
}

/* A metafile DC deleted before it is closed takes its records with it. */
static void check_dropped(void)
{
    void *meta;
    int dropped;

    CALL(meta = CreateMetaFileA(0));
    PatBlt(meta, 0, 0, 2, 2, BLACKNESS);
    CALL(dropped = DeleteDC(meta));
    if (meta != 0 && dropped && GetObjectType(meta) == 0) {
        checks |= APP_GUI_META_DROPPED;
    }
}

void mainCRTStartup(void)
{
    void *meta;
    void *metafile;
    void *canvas;
    void *bitmap;

    CALL(screen = GetDC(0));

    meta = record_metafile();
    CALL(metafile = CloseMetaFile(meta));
    canvas = canvas_open(&bitmap);
    if (metafile != 0 && GetObjectType(metafile) == OBJ_METAFILE && GetObjectType(meta) == 0 &&
        !DeleteObject(metafile) && SelectObject(canvas, metafile) == 0) {
        checks |= APP_GUI_META_CLOSED;
    }
    canvas_close(canvas, bitmap);

    check_enumerated(metafile);
    check_played(metafile);
    check_one_record();
    check_copied(metafile);
    check_colours();
    check_dropped();

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_META_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
