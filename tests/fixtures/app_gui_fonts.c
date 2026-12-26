/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The fonts program: fonts made, selected, measured, drawn, aligned,
 * enumerated and deleted as Windows 95 does them (Q35FONT, ADR-145), in a
 * memory DC so every pixel can be read back. The values are the committed
 * faces': MS Sans Serif 8 here has Windows 95's metrics and widths. With the
 * word "win95" on its command line it expects Windows 95's own faces, as a
 * local assets build has them, where the mapper and the enumeration find
 * strikes the committed faces lack. One created font is left for the
 * process's end to give back. It reports what it found in its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    long cx;
    long cy;
} SIZE;

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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
    long tmAscent;
    long tmDescent;
    long tmInternalLeading;
    long tmExternalLeading;
    long tmAveCharWidth;
    long tmMaxCharWidth;
    long tmWeight;
    long tmOverhang;
    long tmDigitizedAspectX;
    long tmDigitizedAspectY;
    unsigned char tmFirstChar;
    unsigned char tmLastChar;
    unsigned char tmDefaultChar;
    unsigned char tmBreakChar;
    unsigned char tmItalic;
    unsigned char tmUnderlined;
    unsigned char tmStruckOut;
    unsigned char tmPitchAndFamily;
    unsigned char tmCharSet;
} TEXTMETRICA;

typedef struct
{
    LOGFONTA elfLogFont;
    char elfFullName[64];
    char elfStyle[32];
} ENUMLOGFONTA;

typedef int(__stdcall *FONTENUMPROCA)(const ENUMLOGFONTA *font, const TEXTMETRICA *metric,
                                      unsigned long type, long data);

#define ANSI_CHARSET 0
#define DEFAULT_CHARSET 1
#define OEM_CHARSET 255
#define OEM_FIXED_FONT 10
#define SYSTEM_FONT 13
#define DEVICE_DEFAULT_FONT 14
#define OBJ_FONT 6
#define TRANSPARENT 1
#define OPAQUE 2
#define TA_UPDATECP 1
#define TA_RIGHT 2
#define TA_CENTER 6
#define TA_BOTTOM 8
#define TA_BASELINE 24
#define ETO_OPAQUE 2
#define ETO_CLIPPED 4
#define MM_TEXT 1
#define MM_LOMETRIC 2
#define RASTER_FONTTYPE 1
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define RED 0x000000FFUL

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) void *__stdcall CreateFontA(int nHeight, int nWidth, int nEscapement,
                                                 int nOrientation, int fnWeight,
                                                 unsigned long fdwItalic,
                                                 unsigned long fdwUnderline,
                                                 unsigned long fdwStrikeOut,
                                                 unsigned long fdwCharSet,
                                                 unsigned long fdwOutputPrecision,
                                                 unsigned long fdwClipPrecision,
                                                 unsigned long fdwQuality,
                                                 unsigned long fdwPitchAndFamily,
                                                 const char *lpszFace);
__declspec(dllimport) void *__stdcall CreateFontIndirectA(const LOGFONTA *lplf);
__declspec(dllimport) int __stdcall GetTextMetricsA(void *hdc, TEXTMETRICA *lptm);
__declspec(dllimport) int __stdcall GetTextFaceA(void *hdc, int nCount, char *lpFaceName);
__declspec(dllimport) int __stdcall GetTextExtentPointA(void *hdc, const char *lpString, int c,
                                                       SIZE *lpSize);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                         SIZE *lpSize);
__declspec(dllimport) int __stdcall GetCharWidthA(void *hdc, unsigned int iFirstChar,
                                                 unsigned int iLastChar, int *lpBuffer);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                            const char *lpString, int cchString);
__declspec(dllimport) int __stdcall ExtTextOutA(void *hdc, int X, int Y, unsigned int fuOptions,
                                               const RECT *lprc, const char *lpString,
                                               unsigned int cbCount, const int *lpDx);
__declspec(dllimport) unsigned int __stdcall SetTextAlign(void *hdc, unsigned int fMode);
__declspec(dllimport) unsigned int __stdcall GetTextAlign(void *hdc);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetCurrentPositionEx(void *hdc, POINT *lpPoint);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int iBkMode);
__declspec(dllimport) int __stdcall SetMapMode(void *hdc, int fnMapMode);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall EnumFontFamiliesA(void *hdc, const char *lpszFamily,
                                                     FONTENUMPROCA lpEnumFontFamProc, long lParam);
/* Its callback's LOGFONTA and TEXTMETRICA begin EnumFontFamiliesA's two structures. */
__declspec(dllimport) int __stdcall EnumFontsA(void *hdc, const char *lpFaceName,
                                              FONTENUMPROCA lpFontFunc, long lParam);
__declspec(dllimport) long __stdcall GetDialogBaseUnits(void);
__declspec(dllimport) char *__stdcall GetCommandLineA(void);

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *dc;
static int windows_faces;

static int same_text(const char *one, const char *other)
{
    while (*one != '\0' && *one == *other) {
        one++;
        other++;
    }
    return *one == *other;
}

static void *sans(int weight, int italic)
{
    return CreateFontA(-11, 0, 0, 0, weight, (unsigned long) italic, 0, 0, DEFAULT_CHARSET, 0, 0,
                       0, 0, "MS Sans Serif");
}

static void blank(void)
{
    RECT all = {0, 0, 64, 32};

    FillRect(dc, &all, GetStockObject(0));
}

/* Inked pixels in the 64x32 bitmap, black text on white. */
static int ink(void)
{
    int count = 0;
    int x;
    int y;

    for (y = 0; y < 32; y++) {
        for (x = 0; x < 64; x++) {
            count += GetPixel(dc, x, y) != WHITE;
        }
    }
    return count;
}

/* Made from arguments and from a LOGFONTA; both read back as given. */
static unsigned long check_create(void)
{
    LOGFONTA asked = {-13, 0, 0, 0, 700, 1, 0, 1, ANSI_CHARSET, 0, 0, 0, 0x22, "Courier"};
    LOGFONTA got;
    void *made;
    void *indirect;
    int answer[3];

    CALL(made = sans(700, 0));
    CALL(indirect = CreateFontIndirectA(&asked));
    CALL(answer[0] = GetObjectA(indirect, sizeof(got), &got));
    CALL(answer[1] = GetObjectA(made, 0, 0));
    CALL(answer[2] = (int) GetObjectType(made));
    DeleteObject(made);
    DeleteObject(indirect);

    return made != 0 && indirect != 0 && made != indirect && answer[0] == 60 &&
                   got.lfHeight == -13 && got.lfWeight == 700 && got.lfItalic == 1 &&
                   got.lfStrikeOut == 1 && got.lfPitchAndFamily == 0x22 &&
                   same_text(got.lfFaceName, "Courier") && answer[1] == 60 && answer[2] == OBJ_FONT
               ? APP_GUI_FONTS_CREATE
               : 0;
}

/* MS Sans Serif 8 and its synthesized bold, as Q35FONT stocktm and tm read them. */
static unsigned long check_metrics(void)
{
    TEXTMETRICA plain;
    TEXTMETRICA bold;
    char face[32];
    void *regular = sans(400, 0);
    void *heavy = sans(700, 0);
    void *old = SelectObject(dc, regular);
    int length;

    CALL(GetTextMetricsA(dc, &plain));
    CALL(length = GetTextFaceA(dc, sizeof(face), face));
    SelectObject(dc, heavy);
    CALL(GetTextMetricsA(dc, &bold));
    SelectObject(dc, old);
    DeleteObject(regular);
    DeleteObject(heavy);

    return plain.tmHeight == 13 && plain.tmAscent == 11 && plain.tmDescent == 2 &&
                   plain.tmInternalLeading == 2 && plain.tmExternalLeading == 0 &&
                   plain.tmAveCharWidth == 5 && plain.tmMaxCharWidth == 11 &&
                   plain.tmWeight == 400 && plain.tmOverhang == 0 &&
                   plain.tmPitchAndFamily == 0x21 && plain.tmCharSet == ANSI_CHARSET &&
                   same_text(face, "MS Sans Serif") && length == 14 && bold.tmWeight == 700 &&
                   bold.tmOverhang == 1 && bold.tmAveCharWidth == 6 && bold.tmMaxCharWidth == 12
               ? APP_GUI_FONTS_METRICS
               : 0;
}

/* "Hello" 24 regular, 30 bold; W's width 11 and 13; an empty string 0 by 0 (Q35FONT ext). */
static unsigned long check_extents(void)
{
    SIZE plain = {0, 0};
    SIZE bold = {0, 0};
    SIZE bold32 = {0, 0};
    SIZE empty = {7, 7};
    int widths[4];
    void *regular = sans(400, 0);
    void *heavy = sans(700, 0);
    void *old = SelectObject(dc, regular);

    CALL(GetTextExtentPointA(dc, "Hello", 5, &plain));
    CALL(GetCharWidthA(dc, 'W', 'W', &widths[0]));
    CALL(GetCharWidthA(dc, 'i', 'l', &widths[1]));
    SelectObject(dc, heavy);
    CALL(GetTextExtentPointA(dc, "Hello", 5, &bold));
    CALL(GetTextExtentPoint32A(dc, "Hello", 5, &bold32));
    CALL(GetTextExtentPointA(dc, "", 0, &empty));
    CALL(GetCharWidthA(dc, 'W', 'W', &widths[3]));
    SelectObject(dc, old);
    DeleteObject(regular);
    DeleteObject(heavy);

    return plain.cx == 24 && plain.cy == 13 && bold.cx == 30 && bold.cy == 13 &&
                   bold32.cx == 30 && bold32.cy == 13 && empty.cx == 0 && empty.cy == 0 &&
                   widths[0] == 11 && widths[1] == 2 && widths[2] == 2 && widths[3] == 13
               ? APP_GUI_FONTS_EXTENTS
               : 0;
}

/*
 * The mapper: what a size or a face the faces lack becomes. Windows 95's own
 * have MS Sans Serif 24 and Small Fonts 8 to triple, and MS Serif, loaded
 * before MS Sans Serif, for a face nobody has (Q35FONT tm).
 */
static unsigned long check_mapping(void)
{
    static const struct
    {
        const char *face;
        int height;
        int weight;
        int cell;
        const char *chosen;
        int windows_cell;
        const char *windows_chosen;
    } requests[] = {
        {"MS Sans Serif", 24, 400, 20, "MS Sans Serif", 24, "MS Sans Serif"},
        {"Fixedsys", -21, 400, 30, "Fixedsys", 30, "Fixedsys"},
        {"Small Fonts", 24, 400, 22, "Small Fonts", 24, "Small Fonts"},
        {"System", 8, 400, 16, "System", 16, "System"},
        {"No Such Face", 16, 400, 16, "MS Sans Serif", 16, "MS Serif"},
        {"No Such Face", 16, 700, 16, "System", 16, "System"},
    };
    unsigned int index;
    int ok = 1;

    for (index = 0; index < sizeof(requests) / sizeof(requests[0]); index++) {
        TEXTMETRICA metrics;
        char face[32];
        void *font = CreateFontA(requests[index].height, 0, 0, 0, requests[index].weight, 0, 0, 0,
                                 DEFAULT_CHARSET, 0, 0, 0, 0, requests[index].face);
        void *old = SelectObject(dc, font);

        GetTextMetricsA(dc, &metrics);
        GetTextFaceA(dc, sizeof(face), face);
        SelectObject(dc, old);
        DeleteObject(font);
        ok = ok &&
             metrics.tmHeight ==
                 (windows_faces ? requests[index].windows_cell : requests[index].cell) &&
             same_text(face, windows_faces ? requests[index].windows_chosen : requests[index].chosen);
    }

    return ok ? APP_GUI_FONTS_MAPPING : 0;
}

/* "HI" regular and bold, and "lI" italic, by their ink (Q35FONT r_HI, b_HI, i_lI). */
static unsigned long check_draw(void)
{
    int count[3];
    void *regular = sans(400, 0);
    void *heavy = sans(700, 0);
    void *slanted = sans(400, 1);
    void *old = SelectObject(dc, regular);

    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, BLACK);
    blank();
    CALL(TextOutA(dc, 2, 2, "HI", 2));
    count[0] = ink();
    int stem = GetPixel(dc, 3, 4) == BLACK && GetPixel(dc, 4, 4) == WHITE;
    SelectObject(dc, heavy);
    blank();
    TextOutA(dc, 2, 2, "HI", 2);
    count[1] = ink();
    int doubled = GetPixel(dc, 4, 4) == BLACK;
    SelectObject(dc, slanted);
    blank();
    TextOutA(dc, 2, 2, "lI", 2);
    count[2] = ink();
    int sheared = GetPixel(dc, 8, 4) == BLACK && GetPixel(dc, 4, 12) == BLACK;
    SelectObject(dc, old);
    DeleteObject(regular);
    DeleteObject(heavy);
    DeleteObject(slanted);

    return count[0] == 31 && count[1] == 57 && count[2] == 18 && stem && doubled && sheared
               ? APP_GUI_FONTS_DRAW
               : 0;
}

__declspec(dllimport) int __stdcall DrawTextA(void *hdc, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);

#define DT_SINGLELINE 0x0020U
#define DT_EXPANDTABS 0x0040U
#define DT_NOPREFIX 0x0800U
#define DT_CALCRECT 0x0400U

/*
 * Two lines of two red cells where the DC counts tenths of a millimetre
 * upwards: the second one is 16 pixels below the first all the same.
 */
static int lines_upwards(void)
{
    RECT page = {0, 0, 500, -100};
    void *old = SelectObject(dc, GetStockObject(SYSTEM_FONT));

    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, RED);
    blank();
    SetMapMode(dc, MM_LOMETRIC);
    DrawTextA(dc, "  \n  ", 5, &page, DT_NOPREFIX);
    SetMapMode(dc, MM_TEXT);
    SelectObject(dc, old);

    return GetPixel(dc, 0, 0) == RED && GetPixel(dc, 0, 15) == RED && GetPixel(dc, 0, 16) == RED &&
           GetPixel(dc, 0, 31) == RED;
}

/* How far DrawTextA lays "a<tab>b" out: the tab stop and b's extent. */
static long tab_line(void)
{
    RECT rect = {0, 0, 0, 0};
    SIZE b;

    CALL(GetTextExtentPoint32A(dc, "b", 1, &b));
    DrawTextA(dc, "a\tb", 3, &rect, DT_CALCRECT | DT_EXPANDTABS | DT_SINGLELINE | DT_NOPREFIX);

    return rect.right - b.cx;
}

/*
 * DrawTextA's tabs: eight of the face's tmAveCharWidth, 40 pixels in a
 * dialog's "8, MS Shell Dlg", which WIN.INI's substitutes make MS Sans Serif
 * 8 (FreeCell's Statistics box, run 4's shot F07), but 64 in the System
 * font, eight of its 52-letter average and not of the 7 it reports (Q30DRAW
 * tab). And its lines, in a DC whose rows count upwards.
 */
static unsigned long check_tabs(void)
{
    void *shell = CreateFontA(-11, 0, 0, 0, 400, 0, 0, 0, DEFAULT_CHARSET, 0, 0, 0, 0,
                              "MS Shell Dlg");
    void *old = SelectObject(dc, shell);
    long dialog = tab_line();
    long system;

    SelectObject(dc, GetStockObject(13));
    system = tab_line();
    SelectObject(dc, old);
    DeleteObject(shell);

    return dialog == 40 && system == 64 && lines_upwards() ? APP_GUI_FONTS_TABS : 0;
}

/* Two spaces in red cells: where each alignment puts them, and the current position. */
static unsigned long check_align(void)
{
    POINT at = {0, 0};
    POINT back = {0, 0};
    void *font = sans(400, 0);
    void *old = SelectObject(dc, font);
    unsigned int previous[2];
    int cells;

    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, RED);
    blank();
    CALL(previous[0] = SetTextAlign(dc, TA_UPDATECP));
    MoveToEx(dc, 30, 16, 0);
    TextOutA(dc, 0, 0, "  ", 2);
    CALL(GetCurrentPositionEx(dc, &at));
    cells = GetPixel(dc, 30, 16) == RED && GetPixel(dc, 35, 28) == RED &&
            GetPixel(dc, 36, 16) == WHITE;
    blank();
    CALL(previous[1] = SetTextAlign(dc, TA_RIGHT | TA_UPDATECP));
    MoveToEx(dc, 30, 16, 0);
    TextOutA(dc, 0, 0, "  ", 2);
    GetCurrentPositionEx(dc, &back);
    cells = cells && GetPixel(dc, 24, 16) == RED && GetPixel(dc, 30, 16) == WHITE;
    SetTextAlign(dc, TA_CENTER | TA_BASELINE);
    blank();
    TextOutA(dc, 20, 12, "  ", 2);
    cells = cells && GetPixel(dc, 17, 1) == RED && GetPixel(dc, 16, 1) == WHITE &&
            GetPixel(dc, 17, 0) == WHITE;
    SetTextAlign(dc, TA_BOTTOM);
    blank();
    TextOutA(dc, 20, 14, "  ", 2);
    cells = cells && GetPixel(dc, 20, 1) == RED && GetPixel(dc, 20, 0) == WHITE;
    SetTextAlign(dc, 0);
    SelectObject(dc, old);
    DeleteObject(font);

    return previous[0] == 0 && previous[1] == TA_UPDATECP && at.x == 36 && at.y == 16 &&
                   back.x == 24 && back.y == 16 && GetTextAlign(dc) == 0 && cells
               ? APP_GUI_FONTS_ALIGN
               : 0;
}

/*
 * Text clipped to a rectangle where the DC counts tenths of a millimetre
 * upwards, so that the rectangle's bottom is a smaller number than its top:
 * one that holds the text whole, and one 11 rows of pixels high.
 */
static int clipped_upwards(void)
{
    RECT page = {0, 0, 500, -100};
    RECT strip = {0, 0, 500, -30};
    void *old = SelectObject(dc, GetStockObject(SYSTEM_FONT));
    int whole;
    int cut;

    blank();
    SetMapMode(dc, MM_LOMETRIC);
    ExtTextOutA(dc, 20, -20, ETO_CLIPPED, &page, "  ", 2, 0);
    SetMapMode(dc, MM_TEXT);
    whole = GetPixel(dc, 8, 8) == RED && GetPixel(dc, 8, 23) == RED && GetPixel(dc, 7, 8) == WHITE;
    blank();
    SetMapMode(dc, MM_LOMETRIC);
    ExtTextOutA(dc, 20, -20, ETO_CLIPPED, &strip, "  ", 2, 0);
    SetMapMode(dc, MM_TEXT);
    cut = GetPixel(dc, 8, 10) == RED && GetPixel(dc, 8, 11) == WHITE;
    SelectObject(dc, old);

    return whole && cut;
}

/*
 * ETO_OPAQUE, ETO_CLIPPED and lpDx (Q35FONT eo, ec, edx, enull), and
 * ETO_CLIPPED where a DC counts its rows upwards.
 */
static unsigned long check_ext_text(void)
{
    static const int spacing[2] = {9, 3};
    RECT wide = {4, 4, 30, 20};
    RECT narrow = {22, 14, 28, 18};
    RECT square = {2, 2, 10, 10};
    void *font = sans(400, 0);
    void *old = SelectObject(dc, font);
    int ok;

    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, RED);
    blank();
    CALL(ExtTextOutA(dc, 20, 12, ETO_OPAQUE, &wide, "  ", 2, 0));
    ok = GetPixel(dc, 4, 4) == RED && GetPixel(dc, 25, 24) == RED && GetPixel(dc, 3, 4) == WHITE &&
         GetPixel(dc, 4, 24) == WHITE;
    blank();
    ExtTextOutA(dc, 20, 12, ETO_CLIPPED | ETO_OPAQUE, &narrow, "    ", 4, 0);
    ok = ok && GetPixel(dc, 22, 14) == RED && GetPixel(dc, 21, 14) == WHITE &&
         GetPixel(dc, 22, 18) == WHITE;
    blank();
    ExtTextOutA(dc, 20, 12, 0, 0, "  ", 2, spacing);
    ok = ok && GetPixel(dc, 31, 12) == RED && GetPixel(dc, 32, 12) == WHITE;
    blank();
    ExtTextOutA(dc, 20, 12, ETO_OPAQUE, &square, 0, 0, 0);
    ok = ok && GetPixel(dc, 2, 2) == RED && GetPixel(dc, 9, 9) == RED && GetPixel(dc, 10, 10) == WHITE &&
         GetPixel(dc, 20, 12) == WHITE;
    ok = clipped_upwards() && ok;
    SelectObject(dc, old);
    DeleteObject(font);

    return ok ? APP_GUI_FONTS_EXT_TEXT : 0;
}

static int families;
static int sizes[8];
static int first_height;
static int first_weight;
static long seen_data;
static unsigned long seen_type;
static char first_face[32];

static int __stdcall count_family(const ENUMLOGFONTA *font, const TEXTMETRICA *metric,
                                  unsigned long type, long data)
{
    if (families == 0) {
        unsigned int index;

        for (index = 0; index < 31 && font->elfLogFont.lfFaceName[index] != '\0'; index++) {
            first_face[index] = font->elfLogFont.lfFaceName[index];
        }
        first_face[index] = '\0';
        first_height = metric->tmHeight;
        first_weight = font->elfLogFont.lfWeight;
    }
    if (families < 8) {
        sizes[families] = metric->tmHeight;
    }
    families++;
    seen_data = data;
    seen_type = type;
    return 1;
}

static int __stdcall stop_at_first(const ENUMLOGFONTA *font, const TEXTMETRICA *metric,
                                   unsigned long type, long data)
{
    (void) font;
    (void) metric;
    (void) type;
    (void) data;
    families++;
    return 0;
}

/*
 * One callback a face, then one a size of MS Sans Serif, 13, 16 and 20 first
 * (six faces and three sizes here, eight and six in Windows 95's own, each
 * followed by the three stand-ins for Windows 95's TrueType families); a
 * callback's 0 stops it.
 */
static unsigned long check_enum(void)
{
    int answer[3];
    int all;
    int sans_sizes;

    families = 0;
    CALL(answer[0] = EnumFontFamiliesA(dc, 0, count_family, 7));
    all = families;
    int face_ok = same_text(first_face, "System") && first_height == 16 && first_weight == 700;
    families = 0;
    CALL(answer[1] = EnumFontFamiliesA(dc, "MS Sans Serif", count_family, 9));
    sans_sizes = families;
    int sizes_ok = sizes[0] == 13 && sizes[1] == 16 && sizes[2] == 20 && seen_data == 9 &&
                   seen_type == RASTER_FONTTYPE;
    families = 0;
    CALL(answer[2] = EnumFontFamiliesA(dc, 0, stop_at_first, 0));

    return answer[0] == 1 && all == (windows_faces ? 11 : 9) && face_ok && answer[1] == 1 &&
                   sans_sizes == (windows_faces ? 6 : 3) && sizes_ok && answer[2] == 0 &&
                   families == 1
               ? APP_GUI_FONTS_ENUM
               : 0;
}

/*
 * EnumFontsA walks the faces EnumFontFamiliesA walks: one callback a face,
 * every size of a named one, a callback's 0 stopping it (PROVISIONAL).
 */
static unsigned long check_enum_fonts(void)
{
    int answer[3];
    int all;
    int sans_sizes;

    families = 0;
    CALL(answer[0] = EnumFontsA(dc, 0, count_family, 7));
    all = families;
    int face_ok = same_text(first_face, "System") && first_height == 16 && first_weight == 700;
    families = 0;
    CALL(answer[1] = EnumFontsA(dc, "MS Sans Serif", count_family, 9));
    sans_sizes = families;
    int sizes_ok = sizes[0] == 13 && sizes[1] == 16 && sizes[2] == 20 && seen_data == 9 &&
                   seen_type == RASTER_FONTTYPE;
    families = 0;
    CALL(answer[2] = EnumFontsA(dc, 0, stop_at_first, 0));

    return answer[0] == 1 && all == (windows_faces ? 11 : 9) && face_ok && answer[1] == 1 &&
                   sans_sizes == (windows_faces ? 6 : 3) && sizes_ok && answer[2] == 0 &&
                   families == 1
               ? APP_GUI_FONTS_ENUM_FONTS
               : 0;
}

/* A selected font deleted: TRUE and nothing happens until it is deselected (Q14GDI's rule). */
static unsigned long check_delete(void)
{
    void *font = sans(400, 0);
    void *old = SelectObject(dc, font);
    int deleted[2];
    unsigned long kept;
    unsigned long gone;

    CALL(deleted[0] = DeleteObject(font));
    kept = GetObjectType(font);
    SelectObject(dc, old);
    CALL(deleted[1] = DeleteObject(font));
    gone = GetObjectType(font);

    return deleted[0] && kept == OBJ_FONT && deleted[1] && gone == 0 ? APP_GUI_FONTS_DELETE : 0;
}

/* The stock fonts' LOGFONTAs and what DEVICE_DEFAULT_FONT and SYSTEM_FONT draw with (Q35FONT stock). */
static unsigned long check_stock(void)
{
    LOGFONTA oem;
    LOGFONTA device;
    TEXTMETRICA system;
    char face[32];
    void *old;

    CALL(GetObjectA(GetStockObject(OEM_FIXED_FONT), sizeof(oem), &oem));
    GetObjectA(GetStockObject(DEVICE_DEFAULT_FONT), sizeof(device), &device);
    old = SelectObject(dc, GetStockObject(DEVICE_DEFAULT_FONT));
    GetTextFaceA(dc, sizeof(face), face);
    SelectObject(dc, GetStockObject(SYSTEM_FONT));
    GetTextMetricsA(dc, &system);
    SelectObject(dc, old);

    return oem.lfHeight == 12 && oem.lfWidth == 8 && oem.lfWeight == 0 &&
                   oem.lfCharSet == OEM_CHARSET && oem.lfPitchAndFamily == 1 &&
                   same_text(oem.lfFaceName, "Terminal") && device.lfHeight == 0 &&
                   device.lfFaceName[0] == '\0' && same_text(face, "Courier") &&
                   system.tmHeight == 16 && system.tmAscent == 13 && system.tmAveCharWidth == 7 &&
                   system.tmMaxCharWidth == 14 && system.tmWeight == 700 &&
                   system.tmPitchAndFamily == 0x21 && GetDialogBaseUnits() == 0x00100008L
               ? APP_GUI_FONTS_STOCK
               : 0;
}

void mainCRTStartup(void)
{
    unsigned long bits = 0;
    void *screen = GetDC(0);
    void *bitmap;
    void *previous;
    const char *word = GetCommandLineA();

    while (*word != '\0' && *word != ' ') {
        word++;
    }
    while (*word == ' ') {
        word++;
    }
    windows_faces = same_text(word, "win95");

    dc = CreateCompatibleDC(screen);
    bitmap = CreateCompatibleBitmap(screen, 64, 32);
    previous = SelectObject(dc, bitmap);

    bits |= check_create();
    bits |= check_metrics();
    bits |= check_extents();
    bits |= check_mapping();
    bits |= check_draw();
    bits |= check_align();
    bits |= check_ext_text();
    bits |= check_enum();
    bits |= check_enum_fonts();
    bits |= check_delete();
    bits |= check_stock();
    bits |= check_tabs();

    /* Left for the process's end to give back. */
    SelectObject(dc, sans(400, 0));

    SelectObject(dc, previous);
    DeleteObject(bitmap);
    DeleteDC(dc);
    ReleaseDC(0, screen);
    if (stack_balanced) {
        bits |= APP_GUI_FONTS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
