/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * What the calls that set and draw leave in a metafile in memory, and what they
 * answer on its DC. Each part has a metafile of its own: a line for each call
 * with its answer, then the header's size in words, its objects and its longest
 * record, then each record's function and its words, a long one's on several
 * lines. Windows 95 prints the same lines (Q121MFR).
 */

#include "app_support.h"

typedef struct
{
    long x;
    long y;
} POINT;

__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) void *__stdcall CloseMetaFile(void *hdc);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) unsigned int __stdcall GetMetaFileBitsEx(void *hmf, unsigned int nSize,
                                                               void *lpvData);
__declspec(dllimport) int __stdcall SetROP2(void *hdc, int fnDrawMode);
__declspec(dllimport) int __stdcall SetPolyFillMode(void *hdc, int iPolyFillMode);
__declspec(dllimport) int __stdcall SetStretchBltMode(void *hdc, int iStretchMode);
__declspec(dllimport) int __stdcall SetTextCharacterExtra(void *hdc, int nCharExtra);
__declspec(dllimport) int __stdcall SetTextJustification(void *hdc, int nBreakExtra,
                                                         int nBreakCount);
__declspec(dllimport) unsigned long __stdcall SetMapperFlags(void *hdc, unsigned long dwFlag);
__declspec(dllimport) int __stdcall SetWindowOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetWindowExtEx(void *hdc, int nXExtent, int nYExtent,
                                                   POINT *lpSize);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetViewportExtEx(void *hdc, int nXExtent, int nYExtent,
                                                     POINT *lpSize);
__declspec(dllimport) int __stdcall OffsetWindowOrgEx(void *hdc, int nXOffset, int nYOffset,
                                                      POINT *lpPoint);
__declspec(dllimport) int __stdcall OffsetViewportOrgEx(void *hdc, int nXOffset, int nYOffset,
                                                        POINT *lpPoint);
__declspec(dllimport) int __stdcall ScaleWindowExtEx(void *hdc, int Xnum, int Xdenom, int Ynum,
                                                     int Ydenom, POINT *lpSize);
__declspec(dllimport) int __stdcall ScaleViewportExtEx(void *hdc, int Xnum, int Xdenom, int Ynum,
                                                       int Ydenom, POINT *lpSize);
__declspec(dllimport) int __stdcall OffsetClipRgn(void *hdc, int nXOffset, int nYOffset);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall Ellipse(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                            int nBottomRect);
__declspec(dllimport) int __stdcall RoundRect(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect, int nWidth,
                                              int nHeight);
__declspec(dllimport) int __stdcall Arc(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXStartArc, int nYStartArc,
                                        int nXEndArc, int nYEndArc);
__declspec(dllimport) int __stdcall Pie(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXRadial1, int nYRadial1,
                                        int nXRadial2, int nYRadial2);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall Polyline(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);
__declspec(dllimport) int __stdcall SetPixelV(void *hdc, int X, int Y, unsigned long crColor);
__declspec(dllimport) int __stdcall ExtFloodFill(void *hdc, int nXStart, int nYStart,
                                                 unsigned long crColor, unsigned int fuFillType);

typedef struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    unsigned char palPalEntry[4][4];
} LOGPALETTE4;

__declspec(dllimport) void *__stdcall CreatePalette(const LOGPALETTE4 *lplgpl);
__declspec(dllimport) void *__stdcall SelectPalette(void *hdc, void *hpal, int bForceBackground);
__declspec(dllimport) unsigned int __stdcall RealizePalette(void *hdc);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateFontA(
    int nHeight, int nWidth, int nEscapement, int nOrientation, int fnWeight,
    unsigned long fdwItalic, unsigned long fdwUnderline, unsigned long fdwStrikeOut,
    unsigned long fdwCharSet, unsigned long fdwOutputPrecision, unsigned long fdwClipPrecision,
    unsigned long fdwQuality, unsigned long fdwPitchAndFamily, const char *lpszFace);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall Escape(void *hdc, int nEscape, int cbInput,
                                           const char *lpvInData, void *lpvOutData);

/* A METAHEADER's length and, by words, where its size, its objects and its longest record are. */
#define HEADER_WORDS 9U
#define HEADER_SIZE_AT 3U
#define HEADER_OBJECTS_AT 5U
#define HEADER_LONGEST_AT 6U
#define META_CREATEPENINDIRECT 0x02FAU
#define META_CREATEFONTINDIRECT 0x02FBU
#define WORDS_A_LINE 20U
#define MANY_POINTS 70U
#define BLACK_PEN 7
#define DEFAULT_PALETTE 15
#define QUERYESCSUPPORT 8
#define MFCOMMENT 15
#define NEWFRAME 1

static void *meta;
static unsigned short bits[4096];
static char line[400];
static unsigned int line_length;
/* The objects that an answer may name. */
static void *first;
static void *second;

static void put(const char *text)
{
    while (*text != '\0' && line_length < sizeof(line) - 2) {
        line[line_length++] = *text++;
    }
}

static void put_word(unsigned int value)
{
    char text[9];

    app_hex8(value, text);
    put(" ");
    put(text + 4);
}

static void put_number(long value)
{
    char text[11];

    put(value < 0 ? " -" : " ");
    app_dec((unsigned long) (value < 0 ? -value : value), text);
    put(text);
}

static void end_line(void)
{
    unsigned long written;

    line[line_length++] = '\r';
    line[line_length++] = '\n';
    WriteFile(GetStdHandle(STD_OUTPUT_HANDLE), line, line_length, &written, 0);
    line_length = 0;
}

static void begin(void)
{
    meta = CreateMetaFileA(0);
}

static void answers(const char *call, long answer)
{
    put(call);
    put(":");
    put_number(answer);
    end_line();
}

static void answers_with(const char *call, void *object)
{
    put(call);
    put(object == 0                                ? ": nothing"
        : object == first                          ? ": the first"
        : object == second                         ? ": the second"
        : object == GetStockObject(DEFAULT_PALETTE) ? ": the default palette"
                                                   : ": another");
    end_line();
}

static void finish(void)
{
    void *made = CloseMetaFile(meta);
    unsigned int size = GetMetaFileBitsEx(made, sizeof(bits), bits) / 2U;
    unsigned int at = HEADER_WORDS;

    put("  words");
    put_number(bits[HEADER_SIZE_AT]);
    put(", objects");
    put_number(bits[HEADER_OBJECTS_AT]);
    put(", longest");
    put_number(bits[HEADER_LONGEST_AT]);
    end_line();
    while (at + 3U < size && bits[at + 2U] != 0) {
        unsigned int words = bits[at];
        /* A pen's record and a font's end in what is GDI's own. */
        unsigned int shown = bits[at + 2U] == META_CREATEPENINDIRECT ||
                                     bits[at + 2U] == META_CREATEFONTINDIRECT
                                 ? words - 1U
                                 : words;
        unsigned int index;

        put(" ");
        put_word(bits[at + 2U]);
        put(":");
        for (index = 3; index < shown; index++) {
            if (index > 3 && (index - 3U) % WORDS_A_LINE == 0) {
                end_line();
                put("       ");
            }
            put_word(bits[at + index]);
        }
        end_line();
        at += words;
    }
    DeleteMetaFile(made);
}

/* The answer is never what was set before, and a mode that there is not is kept as well. */
static void settings(void)
{
    begin();
    answers("SetROP2", SetROP2(meta, 7));
    answers("SetROP2 of no mode", SetROP2(meta, 99));
    answers("SetPolyFillMode", SetPolyFillMode(meta, 2));
    answers("SetStretchBltMode", SetStretchBltMode(meta, 3));
    answers("SetTextCharacterExtra", SetTextCharacterExtra(meta, 4));
    answers("SetTextJustification", SetTextJustification(meta, 9, 3));
    answers("SetMapperFlags", (long) SetMapperFlags(meta, 1));
    finish();
}

/* The numbers before are asked for too: there are none, and 1 and 0 are left there. */
static void origins(void)
{
    POINT before = {77, 88};

    begin();
    answers("SetWindowOrgEx", SetWindowOrgEx(meta, 1, 2, &before));
    answers("  x before", before.x);
    answers("  y before", before.y);
    before.x = 77;
    answers("SetWindowExtEx", SetWindowExtEx(meta, 11, 12, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("SetViewportOrgEx", SetViewportOrgEx(meta, 13, 14, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("SetViewportExtEx", SetViewportExtEx(meta, 3, -4, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("OffsetWindowOrgEx", OffsetWindowOrgEx(meta, 5, -6, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("OffsetViewportOrgEx", OffsetViewportOrgEx(meta, 7, 8, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("ScaleWindowExtEx", ScaleWindowExtEx(meta, 5, 6, 7, 8, &before));
    answers("  x before", before.x);
    before.x = 77;
    answers("ScaleViewportExtEx", ScaleViewportExtEx(meta, 1, 2, 3, 4, &before));
    answers("  x before", before.x);
    answers("OffsetClipRgn", OffsetClipRgn(meta, 9, 10));
    finish();
}

static void lines_and_shapes(void)
{
    begin();
    answers("MoveToEx", MoveToEx(meta, 10, -20, 0));
    answers("LineTo", LineTo(meta, 30, 40));
    answers("LineTo past a word", LineTo(meta, 0x12345, -40000));
    answers("Rectangle", Rectangle(meta, 1, 2, 30, 40));
    answers("Rectangle, turned", Rectangle(meta, 30, 40, 1, 2));
    answers("Ellipse", Ellipse(meta, 1, 2, 30, 40));
    answers("RoundRect", RoundRect(meta, 1, 2, 30, 40, 5, 6));
    answers("Arc", Arc(meta, 1, 2, 30, 40, 5, 6, 7, 8));
    answers("Pie", Pie(meta, 1, 2, 30, 40, 5, 6, 7, 8));
    finish();
}

static void points_and_pixels(void)
{
    static const POINT few[4] = {{1, 2}, {30, 4}, {5, 60}, {70, -80}};
    static POINT many[MANY_POINTS];
    unsigned int index;

    begin();
    answers("Polygon", Polygon(meta, few, 3));
    answers("Polyline", Polyline(meta, few, 4));
    answers("SetPixel", (long) SetPixel(meta, 3, 4, 0x123456UL));
    answers("SetPixelV", SetPixelV(meta, 5, 6, 0x654321UL));
    answers("ExtFloodFill", ExtFloodFill(meta, 7, 8, 0x111213UL, 1));
    finish();
    for (index = 0; index < MANY_POINTS; index++) {
        many[index].x = (long) index;
        many[index].y = (long) (1000 + index);
    }
    begin();
    answers("Polyline of seventy", Polyline(meta, many, MANY_POINTS));
    finish();
}

/* A palette is made once in the records, and only selected after that. */
static void palettes(void)
{
    static const LOGPALETTE4 four = {
        0x300, 4, {{1, 2, 3, 0}, {4, 5, 6, 0}, {7, 8, 9, 0}, {10, 11, 12, 0}}};
    static const LOGPALETTE4 two = {0x300, 2, {{20, 21, 22, 0}, {23, 24, 25, 0}}};

    first = CreatePalette(&four);
    second = CreatePalette(&two);
    begin();
    answers("RealizePalette with none selected", (long) RealizePalette(meta));
    answers_with("SelectPalette", SelectPalette(meta, first, 0));
    answers("RealizePalette", (long) RealizePalette(meta));
    answers_with("the same again", SelectPalette(meta, first, 1));
    answers_with("the second", SelectPalette(meta, second, 0));
    answers_with("the first again", SelectPalette(meta, first, 0));
    answers_with("by SelectObject", SelectObject(meta, second));
    answers_with("the default one", SelectPalette(meta, GetStockObject(DEFAULT_PALETTE), 0));
    /* A pen that the records have already is no palette either. */
    answers_with("a pen by SelectObject", SelectObject(meta, GetStockObject(BLACK_PEN)));
    answers_with("the same by SelectPalette", SelectPalette(meta, GetStockObject(BLACK_PEN), 0));
    answers_with("none", SelectPalette(meta, 0, 0));
    finish();
    DeleteObject(first);
    DeleteObject(second);
}

/* Each object as long as Windows 95 writes it: a font has its name and no more. */
static void objects(void)
{
    void *pen = CreatePen(0, 3, 0x010203UL);
    void *brush = CreateSolidBrush(0x040506UL);
    void *font = CreateFontA(-11, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "Arial");
    void *long_font = CreateFontA(-11, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0,
                                  "A name of thirty-one characters");

    put("a pen, a brush and two fonts");
    end_line();
    begin();
    (void) SelectObject(meta, pen);
    (void) SelectObject(meta, brush);
    (void) SelectObject(meta, font);
    (void) SelectObject(meta, long_font);
    finish();
    DeleteObject(long_font);
    DeleteObject(pen);
    DeleteObject(brush);
    DeleteObject(font);
}

/*
 * An object that is no longer selected is deleted in the records too, and its
 * place is the next one's. One that is selected leaves no record, keeps its
 * place, and is what the next of its kind answers. A stock object stays as it
 * is, and so does all of it where nothing is named.
 */
static void deleted_ones(void)
{
    static const LOGPALETTE4 four = {
        0x300, 4, {{1, 2, 3, 0}, {4, 5, 6, 0}, {7, 8, 9, 0}, {10, 11, 12, 0}}};
    void *pen = CreatePen(0, 1, 0x112233UL);
    void *next_pen = CreatePen(0, 2, 0x445566UL);
    void *brush = CreateSolidBrush(0x778899UL);
    void *next_brush = CreateSolidBrush(0xAABBCCUL);
    void *palette = CreatePalette(&four);
    void *next_palette = CreatePalette(&four);
    void *font = CreateFontA(-12, 0, 0, 0, 400, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif");
    void *next_font = CreateFontA(-16, 0, 0, 0, 700, 0, 0, 0, 0, 0, 0, 0, 0, "MS Sans Serif");

    begin();
    first = pen;
    second = brush;
    (void) SelectObject(meta, pen);
    (void) SelectObject(meta, brush);
    (void) SelectPalette(meta, palette, 0);
    answers("DeleteObject of the brush, selected", DeleteObject(brush));
    answers("DeleteObject of the palette, selected", DeleteObject(palette));
    answers_with("SelectObject of the next brush", SelectObject(meta, next_brush));
    first = palette;
    answers_with("SelectPalette of the next", SelectPalette(meta, next_palette, 0));
    first = pen;
    answers_with("SelectObject of the next pen", SelectObject(meta, next_pen));
    answers("DeleteObject of the pen, not selected", DeleteObject(pen));
    second = next_pen;
    answers_with("SelectObject of the black pen", SelectObject(meta, GetStockObject(BLACK_PEN)));
    answers("DeleteObject of the black pen, selected", DeleteObject(GetStockObject(BLACK_PEN)));
    answers("DeleteObject of nothing", DeleteObject(0));
    answers_with("SelectObject of the next pen", SelectObject(meta, next_pen));
    answers("DeleteObject of the black pen, not selected",
            DeleteObject(GetStockObject(BLACK_PEN)));
    answers("DeleteObject of the next pen, selected", DeleteObject(next_pen));
    answers_with("SelectObject of the black pen", SelectObject(meta, GetStockObject(BLACK_PEN)));
    first = font;
    (void) SelectObject(meta, font);
    answers("DeleteObject of the font, selected", DeleteObject(font));
    answers_with("SelectObject of the next font", SelectObject(meta, next_font));
    finish();
    DeleteObject(next_font);
    DeleteObject(next_brush);
    DeleteObject(next_palette);
}

/* Whatever it asks a device, a metafile keeps it. */
static void escapes(void)
{
    static const char asked[2] = {MFCOMMENT, 0};

    begin();
    answers("Escape of five bytes", Escape(meta, MFCOMMENT, 5, "abcdef", 0));
    answers("Escape of four", Escape(meta, MFCOMMENT, 4, "abcdef", 0));
    answers("Escape of none", Escape(meta, MFCOMMENT, 0, 0, 0));
    answers("Escape of four that are not there", Escape(meta, MFCOMMENT, 4, 0, 0));
    answers("QUERYESCSUPPORT", Escape(meta, QUERYESCSUPPORT, 2, asked, 0));
    answers("NEWFRAME", Escape(meta, NEWFRAME, 0, 0, 0));
    finish();
}

void mainCRTStartup(void)
{
    settings();
    origins();
    lines_and_shapes();
    points_and_pixels();
    palettes();
    objects();
    deleted_ones();
    escapes();
    put("end");
    end_line();
    ExitProcess(0);
}
