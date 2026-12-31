/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Text on a metafile DC (ADR-257), as RichEdit draws WordPad's selection into
 * the picture MFC copies with it: what the DC answers when asked of itself,
 * the records each call writes, each object made once into its slot and
 * deleted from it, and the text the records draw when played, the same as
 * the calls draw it straight. The layout and answers are PROVISIONAL until
 * Q100META. It reports through its exit status (ADR-029).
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
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long lfHeight;
    long lfWidth;
    long lfEscapement;
    long lfOrientation;
    long lfWeight;
    unsigned char lfItalic;
    unsigned char lfUnderline;
    unsigned char lfStrikeOut;
    unsigned char lfCharSet;
    unsigned char lfOutPrecision;
    unsigned char lfClipPrecision;
    unsigned char lfQuality;
    unsigned char lfPitchAndFamily;
    char lfFaceName[32];
} LOGFONTA;

typedef struct
{
    long tmHeight;
    long tmRest[13];
} TEXTMETRICA;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateFontIndirectA(const LOGFONTA *lplf);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateMetaFileA(const char *lpszFile);
__declspec(dllimport) void *__stdcall CloseMetaFile(void *hdc);
__declspec(dllimport) unsigned int __stdcall GetMetaFileBitsEx(void *hmf, unsigned int nSize,
                                                               void *lpvData);
__declspec(dllimport) int __stdcall PlayMetaFile(void *hdc, void *hmf);
__declspec(dllimport) int __stdcall EnumMetaFile(void *hdc, void *hmf, void *lpMetaFunc,
                                                 long lParam);
__declspec(dllimport) int __stdcall PlayMetaFileRecord(void *hdc, void *lpHandletable,
                                                       const void *lpMetaRecord, unsigned int nHandles);
__declspec(dllimport) int __stdcall DeleteMetaFile(void *hmf);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) int __stdcall GetTextMetricsA(void *hdc, TEXTMETRICA *lptm);
__declspec(dllimport) int __stdcall GetCharWidthA(void *hdc, unsigned int iFirstChar,
                                                  unsigned int iLastChar, long *lpBuffer);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                          SIZE *lpSize);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int iBkMode);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned int __stdcall SetTextAlign(void *hdc, unsigned int fMode);
__declspec(dllimport) int __stdcall SaveDC(void *hdc);
__declspec(dllimport) int __stdcall RestoreDC(void *hdc, int nSavedDC);
__declspec(dllimport) int __stdcall IntersectClipRect(void *hdc, int nLeftRect, int nTopRect,
                                                      int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall ScaleWindowExtEx(void *hdc, int Xnum, int Xdenom, int Ynum,
                                                     int Ydenom, SIZE *lpSize);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                             const char *lpString, int cbString);
__declspec(dllimport) int __stdcall ExtTextOutA(void *hdc, int X, int Y, unsigned int fuOptions,
                                                const RECT *lprc, const char *lpString,
                                                unsigned int cbCount, const long *lpDx);

#define TECHNOLOGY 2
#define LOGPIXELSX 88
#define DT_METAFILE 5
#define TRANSPARENT 1
#define OPAQUE 2
#define TA_TOP 0
#define ETO_OPAQUE 2
#define ETO_CLIPPED 4
#define PS_SOLID 0
#define WHITENESS 0x00FF0062UL
#define WHITE 0x00FFFFFFUL
#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL

#define META_SAVEDC 0x001E
#define META_SETBKMODE 0x0102
#define META_SETTEXTALIGN 0x012E
#define META_RESTOREDC 0x0127
#define META_SELECTOBJECT 0x012D
#define META_DELETEOBJECT 0x01F0
#define META_SETBKCOLOR 0x0201
#define META_SETTEXTCOLOR 0x0209
#define META_CREATEPENINDIRECT 0x02FA
#define META_CREATEFONTINDIRECT 0x02FB
#define META_CREATEBRUSHINDIRECT 0x02FC
#define META_SCALEWINDOWEXT 0x0410
#define META_INTERSECTCLIPRECT 0x0416
#define META_TEXTOUT 0x0521
#define META_EXTTEXTOUT 0x0A32

#define RECORDS_MOST 32

static unsigned long checks;
static unsigned short bits[2048];
static unsigned int record_count;
static unsigned int record_at[RECORDS_MOST];
static void *screen;
static LOGFONTA described;

static void *font_of(long height, const char *face)
{
    int index;

    described.lfHeight = height;
    for (index = 0; face[index] != 0 && index < 31; index++) {
        described.lfFaceName[index] = face[index];
    }
    described.lfFaceName[index] = 0;

    return CreateFontIndirectA(&described);
}

/* The DC answers TECHNOLOGY as a metafile's and nothing else; the metric calls answer FALSE. */
static int answers_right(void *meta)
{
    TEXTMETRICA metrics;
    long widths[2];
    SIZE size;

    return GetDeviceCaps(meta, TECHNOLOGY) == DT_METAFILE && GetDeviceCaps(meta, LOGPIXELSX) == 0 &&
           !GetTextMetricsA(meta, &metrics) && !GetCharWidthA(meta, 'a', 'b', widths) &&
           !GetTextExtentPoint32A(meta, "Hi", 2, &size);
}

/* The records of a metafile's bytes, by where each starts, in words. */
static unsigned int read_records(void *metafile)
{
    unsigned int size = GetMetaFileBitsEx(metafile, sizeof(bits), bits) / 2U;
    unsigned int at = 9;

    record_count = 0;
    while (at + 3 <= size && record_count < RECORDS_MOST) {
        unsigned int words = bits[at] | ((unsigned int) bits[at + 1] << 16);

        if (bits[at + 2] == 0 || words < 3) {
            break;
        }
        record_at[record_count++] = at;
        at += words;
    }

    return size;
}

static unsigned int function_of(unsigned int index)
{
    return index < record_count ? bits[record_at[index] + 2] : 0;
}

static unsigned int parameter_of(unsigned int index, unsigned int word)
{
    return index < record_count ? bits[record_at[index] + 3 + word] : 0xFFFF;
}

/*
 * The calls RichEdit makes, each its own record in order: a font made once
 * into slot 0, selected twice, and deleted while it is, of which nothing is
 * kept; the texts with their rectangle and advances.
 */
static int records_right(void)
{
    static const unsigned int expected[] = {
        META_SETBKMODE,        META_SAVEDC,        META_INTERSECTCLIPRECT, META_SETTEXTALIGN,
        META_CREATEFONTINDIRECT, META_SELECTOBJECT, META_SETTEXTCOLOR,     META_SETBKCOLOR,
        META_EXTTEXTOUT,       META_SELECTOBJECT,  META_TEXTOUT,           META_RESTOREDC,
        META_SCALEWINDOWEXT,
    };
    static const long advances[2] = {9, 7};
    RECT box = {1, 2, 30, 20};
    SIZE kept = {111, 222};
    void *meta = CreateMetaFileA(0);
    void *font = font_of(-12, "MS Sans Serif");
    void *metafile;
    unsigned int index;
    int right;

    right = answers_right(meta);
    right = right && SetBkMode(meta, TRANSPARENT) && SaveDC(meta) &&
            IntersectClipRect(meta, 1, 2, 30, 20) && SetTextAlign(meta, TA_TOP) == 1 &&
            SelectObject(meta, font) != 0 && SetTextColor(meta, RED) == 1 &&
            SetBkColor(meta, BLUE) == 1 &&
            ExtTextOutA(meta, 3, 4, ETO_CLIPPED, &box, "Hi", 2, advances) &&
            SelectObject(meta, font) == font && TextOutA(meta, 5, 6, "abc", 3) &&
            RestoreDC(meta, -1) && ScaleWindowExtEx(meta, 1, 2, 3, 4, &kept) && kept.cx == 1;
    DeleteObject(font);
    metafile = CloseMetaFile(meta);
    right = right && metafile != 0 && read_records(metafile) != 0 && bits[5] == 1 &&
            record_count == sizeof(expected) / sizeof(expected[0]);
    for (index = 0; right && index < record_count; index++) {
        right = function_of(index) == expected[index];
    }
    /* The clip's rectangle last argument first; the font's slot; the colour's two words. */
    right = right && parameter_of(2, 0) == 20 && parameter_of(2, 3) == 1 &&
            parameter_of(5, 0) == 0 && parameter_of(6, 0) == 0x00FF && parameter_of(6, 1) == 0;
    /* The text's y, x, count, options, rectangle, "Hi" and its advances. */
    right = right && parameter_of(8, 0) == 4 && parameter_of(8, 1) == 3 &&
            parameter_of(8, 2) == 2 && parameter_of(8, 3) == ETO_CLIPPED &&
            parameter_of(8, 4) == 1 && parameter_of(8, 7) == 20 &&
            parameter_of(8, 8) == ('H' | ('i' << 8)) && parameter_of(8, 9) == 9 &&
            parameter_of(8, 10) == 7;
    /* TextOutA's count, its padded text, then y and x; the restore's -1; the scale's four. */
    right = right && parameter_of(10, 0) == 3 && parameter_of(10, 1) == ('a' | ('b' << 8)) &&
            parameter_of(10, 3) == 6 && parameter_of(10, 4) == 5 && parameter_of(11, 0) == 0xFFFF &&
            parameter_of(12, 0) == 4 && parameter_of(12, 3) == 1;
    DeleteMetaFile(metafile);

    return right;
}

/* Two fonts take slots 0 and 1; the first deleted, its slot is the next font's; a pen and a brush take 2 and 3. */
static int slots_right(void)
{
    void *meta = CreateMetaFileA(0);
    void *first = font_of(-12, "MS Sans Serif");
    void *second = font_of(-16, "MS Sans Serif");
    void *third = font_of(-20, "MS Sans Serif");
    void *pen = CreatePen(PS_SOLID, 1, RED);
    void *brush = CreateSolidBrush(BLUE);
    void *metafile;
    int right;

    right = SelectObject(meta, first) != 0 && SelectObject(meta, second) == first;
    DeleteObject(first);
    right = right && SelectObject(meta, third) == second && SelectObject(meta, pen) != 0 &&
            SelectObject(meta, brush) != 0;
    metafile = CloseMetaFile(meta);
    right = right && metafile != 0 && read_records(metafile) != 0 && bits[5] == 4 &&
            function_of(0) == META_CREATEFONTINDIRECT && function_of(1) == META_SELECTOBJECT &&
            parameter_of(1, 0) == 0 && function_of(3) == META_SELECTOBJECT &&
            parameter_of(3, 0) == 1 && function_of(4) == META_DELETEOBJECT &&
            parameter_of(4, 0) == 0 && function_of(5) == META_CREATEFONTINDIRECT &&
            function_of(6) == META_SELECTOBJECT && parameter_of(6, 0) == 0 &&
            function_of(7) == META_CREATEPENINDIRECT && function_of(8) == META_SELECTOBJECT &&
            parameter_of(8, 0) == 2 && function_of(9) == META_CREATEBRUSHINDIRECT;
    DeleteMetaFile(metafile);
    DeleteObject(second);
    DeleteObject(third);
    DeleteObject(pen);
    DeleteObject(brush);

    return right;
}

static void *canvas_open(void **bitmap_out)
{
    void *canvas = CreateCompatibleDC(screen);

    *bitmap_out = CreateCompatibleBitmap(screen, 64, 24);
    SelectObject(canvas, *bitmap_out);
    PatBlt(canvas, 0, 0, 64, 24, WHITENESS);

    return canvas;
}

static void canvas_close(void *canvas, void *bitmap)
{
    DeleteDC(canvas);
    DeleteObject(bitmap);
}

/* Red text, transparent, in a 16-pixel font: "Hello" by TextOutA at (2,2), "Hi" by ExtTextOutA at (44,2). */
static void draw_hello(void *dc, void *font)
{
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, font);
    SetTextColor(dc, RED);
    TextOutA(dc, 2, 2, "Hello", 5);
    ExtTextOutA(dc, 44, 2, 0, 0, "Hi", 2, 0);
}

static int same_canvases(void *a, void *b, int *inked)
{
    int x;
    int y;

    *inked = 0;
    for (y = 0; y < 24; y++) {
        for (x = 0; x < 64; x++) {
            unsigned long pixel = GetPixel(a, x, y);

            if (pixel != GetPixel(b, x, y)) {
                return 0;
            }
            *inked += pixel == RED;
        }
    }

    return 1;
}

/* The text played from the records is the text the calls draw straight, red and nothing more. */
static int played_right(void)
{
    void *font = font_of(-16, "MS Sans Serif");
    void *meta = CreateMetaFileA(0);
    void *straight_bitmap;
    void *played_bitmap;
    void *straight = canvas_open(&straight_bitmap);
    void *played = canvas_open(&played_bitmap);
    void *metafile;
    int inked;
    int right;

    draw_hello(meta, font);
    metafile = CloseMetaFile(meta);
    draw_hello(straight, font);
    right = metafile != 0 && PlayMetaFile(played, metafile) &&
            same_canvases(straight, played, &inked) && inked > 10;
    canvas_close(played, played_bitmap);
    canvas_close(straight, straight_bitmap);
    DeleteMetaFile(metafile);
    DeleteObject(font);

    return right;
}

/* What EnumMetaFile hands its callback, and PlayMetaFileRecord drawing through the table it fills. */
static void *enum_canvas;
static unsigned int enum_objects;

static int __stdcall each_record(void *hdc, void *table, const void *record, int objects, long data)
{
    (void) hdc;
    (void) data;
    enum_objects = (unsigned int) objects;

    return PlayMetaFileRecord(enum_canvas, table, record, (unsigned int) objects) || 1;
}

static int enumerated_right(void)
{
    void *font = font_of(-16, "MS Sans Serif");
    void *meta = CreateMetaFileA(0);
    void *straight_bitmap;
    void *played_bitmap;
    void *straight = canvas_open(&straight_bitmap);
    void *metafile;
    int inked;
    int right;

    enum_canvas = canvas_open(&played_bitmap);
    draw_hello(meta, font);
    metafile = CloseMetaFile(meta);
    draw_hello(straight, font);
    right = metafile != 0 && EnumMetaFile(0, metafile, (void *) each_record, 0) &&
            enum_objects == 1 && same_canvases(straight, enum_canvas, &inked) && inked > 10;
    canvas_close(enum_canvas, played_bitmap);
    canvas_close(straight, straight_bitmap);
    DeleteMetaFile(metafile);
    DeleteObject(font);

    return right;
}

void mainCRTStartup(void)
{
    screen = GetDC(0);

    if (records_right()) {
        checks |= APP_GUI_META_TEXT_RECORDS;
    }
    if (slots_right()) {
        checks |= APP_GUI_META_TEXT_SLOTS;
    }
    if (played_right()) {
        checks |= APP_GUI_META_TEXT_PLAYED;
    }
    if (enumerated_right()) {
        checks |= APP_GUI_META_TEXT_ENUMERATED;
    }

    ReleaseDC(0, screen);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
