/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's pens, arcs, state and font calls MFC and Paint import that GDI here
 * lacked (ADR-250): what each answers and, where it draws, the pixels it
 * leaves in a memory DC; and fills of Paint's picture, a DIB section, in
 * good time and around what stands in their way. The rules no probe
 * measured yet are PROVISIONAL. It reports through its exit status
 * (ADR-029).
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

typedef struct
{
    unsigned int lbStyle;
    unsigned long lbColor;
    long lbHatch;
} LOGBRUSH;

__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Arc(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXStartArc, int nYStartArc,
                                        int nXEndArc, int nYEndArc);
__declspec(dllimport) void *__stdcall ExtCreatePen(unsigned long dwPenStyle, unsigned long dwWidth,
                                                  const LOGBRUSH *lplb, unsigned long dwStyleCount,
                                                  const unsigned long *lpStyle);
__declspec(dllimport) int __stdcall SetArcDirection(void *hdc, int ArcDirection);
__declspec(dllimport) int __stdcall ArcTo(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                          int nBottomRect, int nXRadial1, int nYRadial1,
                                          int nXRadial2, int nYRadial2);
__declspec(dllimport) int __stdcall PolyDraw(void *hdc, const POINT *lppt, const unsigned char *lpbTypes,
                                             int cCount);
__declspec(dllimport) int __stdcall SetColorAdjustment(void *hdc, const void *lpca);
__declspec(dllimport) int __stdcall SelectClipPath(void *hdc, int iMode);
__declspec(dllimport) int __stdcall SetViewportOrgEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall GetViewportOrgEx(void *hdc, POINT *lpPoint);
__declspec(dllimport) int __stdcall OffsetViewportOrgEx(void *hdc, int nXOffset, int nYOffset,
                                                        POINT *lpPoint);
__declspec(dllimport) int __stdcall GetViewportExtEx(void *hdc, SIZE *lpSize);
__declspec(dllimport) int __stdcall GetWindowExtEx(void *hdc, SIZE *lpSize);
__declspec(dllimport) int __stdcall ScaleViewportExtEx(void *hdc, int Xnum, int Xdenom, int Ynum,
                                                       int Ydenom, SIZE *lpSize);
__declspec(dllimport) int __stdcall ScaleWindowExtEx(void *hdc, int Xnum, int Xdenom, int Ynum,
                                                     int Ydenom, SIZE *lpSize);
__declspec(dllimport) int __stdcall GetTextExtentPoint32A(void *hdc, const char *lpString, int c,
                                                          SIZE *lpSize);
__declspec(dllimport) int __stdcall SetTextCharacterExtra(void *hdc, int nCharExtra);
__declspec(dllimport) int __stdcall SetTextJustification(void *hdc, int nBreakExtra,
                                                         int nBreakCount);
__declspec(dllimport) unsigned long __stdcall SetMapperFlags(void *hdc, unsigned long dwFlag);
__declspec(dllimport) int __stdcall Escape(void *hdc, int nEscape, int cbInput, const void *lpvInData,
                                           void *lpvOutData);
__declspec(dllimport) int __stdcall EnumFontFamiliesExA(void *hdc, const void *lpLogfont, void *proc,
                                                        long lParam, unsigned long dwFlags);

__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const BITMAPINFOHEADER *pbmi,
                                                       unsigned int iUsage, void **ppvBits,
                                                       void *hSection, unsigned long dwOffset);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall ExtFloodFill(void *hdc, int nXStart, int nYStart,
                                                 unsigned long crColor, unsigned int fuFillType);
__declspec(dllimport) void *__stdcall CreatePolygonRgn(const POINT *lppt, int cPoints,
                                                       int fnPolyFillMode);
__declspec(dllimport) int __stdcall FillRgn(void *hdc, void *hrgn, void *hbr);
__declspec(dllimport) unsigned long __stdcall GetTickCount(void);
__declspec(dllimport) void *__stdcall CreateDCA(const char *lpszDriver, const char *lpszDevice,
                                               const char *lpszOutput, const void *lpInitData);
__declspec(dllimport) int __stdcall GetDeviceCaps(void *hdc, int nIndex);
__declspec(dllimport) int __stdcall StretchDIBits(void *hdc, int XDest, int YDest, int nDestWidth,
                                                  int nDestHeight, int XSrc, int YSrc,
                                                  int nSrcWidth, int nSrcHeight,
                                                  const void *lpBits, const void *lpBitsInfo,
                                                  unsigned int iUsage, unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall GetDIBits(void *hdc, void *hbmp, unsigned int uStartScan,
                                              unsigned int cScanLines, void *lpvBits, void *lpbi,
                                              unsigned int uUsage);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) int __stdcall SetDIBitsToDevice(void *hdc, int XDest, int YDest,
                                                      unsigned long dwWidth, unsigned long dwHeight,
                                                      int XSrc, int YSrc, unsigned int uStartScan,
                                                      unsigned int cScanLines, const void *lpvBits,
                                                      const void *lpbmi, unsigned int fuColorUse);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);

#define WHITENESS 0x00FF0062UL
#define BLACKNESS 0x00000042UL
#define WHITE 0xFFFFFFUL
#define BLACK_BRUSH 4
#define FLOODFILLSURFACE 1
#define ALTERNATE 1
#define DIB_RGB_COLORS 0
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define BLACK 0x000000UL
#define PS_SOLID 0UL
#define PS_GEOMETRIC 0x00010000UL
#define PS_ENDCAP_FLAT 0x00000200UL
#define BS_SOLID 0
#define AD_COUNTERCLOCKWISE 1
#define AD_CLOCKWISE 2
#define RGN_COPY 5
#define ERROR_CALL_NOT_IMPLEMENTED 120UL

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;
static void *canvas;
static void *canvas_bitmap;

static void canvas_open(void)
{
    canvas = CreateCompatibleDC(screen);
    canvas_bitmap = CreateCompatibleBitmap(screen, 40, 40);
    SelectObject(canvas, canvas_bitmap);
    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
}

static void canvas_close(void)
{
    DeleteDC(canvas);
    DeleteObject(canvas_bitmap);
}

static int black_at(int x, int y)
{
    return GetPixel(canvas, x, y) == BLACK;
}

/* A geometric pen as wide as asked; a cosmetic one wider than one pixel is refused. */
static void check_ext_pen(void)
{
    LOGBRUSH brush = {BS_SOLID, BLACK, 0};
    void *wide;
    void *refused;

    canvas_open();
    CALL(wide = ExtCreatePen(PS_GEOMETRIC | PS_SOLID | PS_ENDCAP_FLAT, 3, &brush, 0, 0));
    CALL(refused = ExtCreatePen(PS_SOLID, 2, &brush, 0, 0));
    SelectObject(canvas, wide);
    MoveToEx(canvas, 5, 10, 0);
    LineTo(canvas, 25, 10);
    if (wide != 0 && refused == 0 && black_at(15, 10) && black_at(15, 11) && black_at(15, 9) &&
        !black_at(15, 13)) {
        checks |= APP_GUI_GDIS_EXT_PEN;
    }
    canvas_close();
    DeleteObject(wide);
}

/* Counterclockwise from the right to the top is a quarter; clockwise, the other three. */
static void check_arc_direction(void)
{
    int previous;
    int refused;
    int top_right;
    int bottom_left;

    canvas_open();
    Arc(canvas, 2, 2, 32, 32, 32, 17, 17, 2);
    top_right = black_at(27, 6) || black_at(28, 7) || black_at(26, 5);
    bottom_left = black_at(6, 27) || black_at(7, 28) || black_at(5, 26);
    if (!top_right || bottom_left) {
        canvas_close();
        return;
    }
    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
    CALL(previous = SetArcDirection(canvas, AD_CLOCKWISE));
    CALL(refused = SetArcDirection(canvas, 5));
    Arc(canvas, 2, 2, 32, 32, 32, 17, 17, 2);
    top_right = black_at(27, 6) || black_at(28, 7) || black_at(26, 5);
    bottom_left = black_at(6, 27) || black_at(7, 28) || black_at(5, 26);
    if (previous == AD_COUNTERCLOCKWISE && refused == 0 && !top_right && bottom_left) {
        checks |= APP_GUI_GDIS_ARC_DIRECTION;
    }
    canvas_close();
}

/* ArcTo, PolyDraw and SetColorAdjustment are Windows 95's failing stubs. */
static void check_stubs(void)
{
    static const POINT points[2] = {{1, 1}, {2, 2}};
    static const unsigned char types[2] = {6, 2};
    static unsigned char adjustment[24];
    int arc_to;
    int poly_draw;
    int adjust;
    unsigned long errors[3];

    canvas_open();
    SetLastError(0);
    CALL(arc_to = ArcTo(canvas, 0, 0, 10, 10, 10, 5, 5, 0));
    errors[0] = GetLastError();
    SetLastError(0);
    CALL(poly_draw = PolyDraw(canvas, points, types, 2));
    errors[1] = GetLastError();
    SetLastError(0);
    CALL(adjust = SetColorAdjustment(canvas, adjustment));
    errors[2] = GetLastError();
    if (!arc_to && !poly_draw && !adjust && errors[0] == ERROR_CALL_NOT_IMPLEMENTED &&
        errors[1] == ERROR_CALL_NOT_IMPLEMENTED && errors[2] == ERROR_CALL_NOT_IMPLEMENTED) {
        checks |= APP_GUI_GDIS_STUBS;
    }

    /* No path was begun, so there is none to clip by. */
    if (!SelectClipPath(canvas, RGN_COPY)) {
        checks |= APP_GUI_GDIS_CLIP_PATH;
    }
    canvas_close();
}

/* MM_TEXT's extents are one by one, and scaling them changes nothing; the viewport's origin moves. */
static void check_mapping(void)
{
    SIZE viewport = {0, 0};
    SIZE window = {0, 0};
    SIZE scaled = {0, 0};
    SIZE scaled_window = {0, 0};
    POINT origin = {0, 0};
    POINT before = {0, 0};
    POINT after = {0, 0};
    int answers;

    canvas_open();
    CALL(answers = GetViewportExtEx(canvas, &viewport) && GetWindowExtEx(canvas, &window));
    SetViewportOrgEx(canvas, 5, 6, 0);
    CALL(GetViewportOrgEx(canvas, &origin));
    CALL(OffsetViewportOrgEx(canvas, 2, 3, &before));
    GetViewportOrgEx(canvas, &after);
    CALL(answers = answers && ScaleViewportExtEx(canvas, 2, 1, 2, 1, &scaled) &&
                   ScaleWindowExtEx(canvas, 3, 1, 3, 1, &scaled_window));
    if (answers && viewport.cx == 1 && viewport.cy == 1 && window.cx == 1 && window.cy == 1 &&
        origin.x == 5 && origin.y == 6 && before.x == 5 && before.y == 6 && after.x == 7 &&
        after.y == 9 && scaled.cx == 1 && scaled_window.cy == 1) {
        checks |= APP_GUI_GDIS_MAPPING;
    }
    canvas_close();
}

/* Extra space after each character, then shared among the spaces, as the extents show. */
static void check_text_space(void)
{
    SIZE plain;
    SIZE extra;
    SIZE plain_spaced;
    SIZE justified;
    int previous;
    unsigned long flags_before;
    unsigned long flags_after;
    int escaped;
    static const int escape = 4;

    canvas_open();
    GetTextExtentPoint32A(canvas, "ab", 2, &plain);
    CALL(previous = SetTextCharacterExtra(canvas, 3));
    GetTextExtentPoint32A(canvas, "ab", 2, &extra);
    SetTextCharacterExtra(canvas, 0);
    if (previous == 0 && extra.cx == plain.cx + 6 && extra.cy == plain.cy) {
        checks |= APP_GUI_GDIS_CHAR_EXTRA;
    }

    GetTextExtentPoint32A(canvas, "a b", 3, &plain_spaced);
    CALL(SetTextJustification(canvas, 10, 1));
    GetTextExtentPoint32A(canvas, "a b", 3, &justified);
    SetTextJustification(canvas, 0, 0);
    if (justified.cx == plain_spaced.cx + 10) {
        checks |= APP_GUI_GDIS_JUSTIFICATION;
    }

    CALL(flags_before = SetMapperFlags(canvas, 1));
    CALL(flags_after = SetMapperFlags(canvas, 0));
    CALL(escaped = Escape(canvas, 8, sizeof(escape), &escape, 0));
    if (flags_before == 0 && flags_after == 1 && escaped == 0) {
        checks |= APP_GUI_GDIS_MAPPER_ESCAPE;
    }
    canvas_close();
}

/* An ENUMLOGFONTEXA: the LOGFONTA, then the full name, style and script. */
typedef struct
{
    unsigned char logfont[60];
    char full_name[64];
    char style[32];
    char script[32];
} ENUMLOGFONTEXA;

static unsigned long fonts_heard;
static unsigned long fonts_wrong;
static unsigned long western_heard;

static int __stdcall font_heard(const ENUMLOGFONTEXA *font, const void *metric,
                                unsigned long type, long wanted)
{
    (void) metric;
    (void) type;

    fonts_heard++;
    if (wanted >= 0 && font->logfont[23] != (unsigned char) wanted) {
        fonts_wrong++;
    }
    if (font->logfont[23] == 0 && app_text_equal(font->script, "Western")) {
        western_heard++;
    }

    return 1;
}

static int __stdcall font_first(const ENUMLOGFONTEXA *font, const void *metric,
                                unsigned long type, long wanted)
{
    (void) font;
    (void) metric;
    (void) type;
    (void) wanted;

    fonts_heard++;

    return 0;
}

/*
 * Every face in every character set with DEFAULT_CHARSET, the ANSI ones
 * named Western; only the OEM faces with OEM_CHARSET; a callback answering 0
 * stops it.
 */
static void check_enum_fonts(void)
{
    static unsigned char logfont[60];
    unsigned long every;
    int stopped;

    canvas_open();
    logfont[23] = 1;
    fonts_heard = fonts_wrong = western_heard = 0;
    CALL(EnumFontFamiliesExA(canvas, logfont, (void *) font_heard, -1, 0));
    every = fonts_heard;

    logfont[23] = 255;
    fonts_heard = fonts_wrong = 0;
    CALL(EnumFontFamiliesExA(canvas, logfont, (void *) font_heard, 255, 0));

    if (every >= 2 && western_heard >= 1 && fonts_heard >= 1 && fonts_heard < every &&
        fonts_wrong == 0) {
        logfont[23] = 1;
        fonts_heard = 0;
        CALL(stopped = EnumFontFamiliesExA(canvas, logfont, (void *) font_first, 0, 0));
        if (stopped == 0 && fonts_heard == 1) {
            checks |= APP_GUI_GDIS_ENUM_FONTS;
        }
    }
    canvas_close();
}

#define HORZRES 8

/*
 * CreateDCA for the display makes a DC of the whole screen, which draws
 * where the screen's own DC reads and which DeleteDC frees; for any other
 * driver, a printer's, it makes none (there is no printer).
 */
static void check_display_dc(void)
{
    void *display;
    void *printer;
    int wide = 0;
    int drawn = 0;
    int deleted = 0;

    CALL(display = CreateDCA("DISPLAY", 0, 0, 0));
    CALL(printer = CreateDCA("WINSPOOL", "Printer", 0, 0));
    if (display != 0) {
        CALL(wide = GetDeviceCaps(display, HORZRES));
        SetPixel(display, 630, 470, RGB(0xFF, 0, 0));
        drawn = GetPixel(screen, 630, 470) == RGB(0xFF, 0, 0);
        CALL(deleted = DeleteDC(display));
    }
    if (wide == 640 && drawn && deleted && printer == 0) {
        checks |= APP_GUI_GDIS_DISPLAY_DC;
    }
}

#define SRCCOPY 0x00CC0020UL

/*
 * A 1-bit DIB of black drawn into a 1-bit DIB section made white, by
 * StretchDIBits and by SetDIBitsToDevice, over the section's left half: the
 * black shows there and the white stays beside it, as Paint's monochrome
 * save draws its picture back into such a section.
 */
static void check_dib_into_mono(void)
{
    static const struct
    {
        BITMAPINFOHEADER header;
        unsigned long colors[2];
    } mono = {{40, 64, 8, 1, 1, 0, 0, 0, 0, 2, 0}, {0x000000UL, 0xFFFFFFUL}};
    static const unsigned char black[8 * 8];
    unsigned char *bits = 0;
    void *memory;
    void *section;
    int stretched = 0;
    int set = 0;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(section = CreateDIBSection(memory, &mono.header, DIB_RGB_COLORS, (void **) &bits, 0, 0));
    if (memory != 0 && section != 0 && bits != 0) {
        SelectObject(memory, section);
        PatBlt(memory, 0, 0, 64, 8, WHITENESS);
        CALL(StretchDIBits(memory, 0, 0, 32, 8, 0, 0, 32, 8, black, &mono, DIB_RGB_COLORS, SRCCOPY));
        stretched = GetPixel(memory, 5, 3) == BLACK && GetPixel(memory, 40, 3) == WHITE &&
                    bits[3 * 8] == 0x00 && bits[3 * 8 + 4] == 0xFF;
        PatBlt(memory, 0, 0, 64, 8, WHITENESS);
        CALL(SetDIBitsToDevice(memory, 0, 0, 32, 8, 0, 0, 0, 8, black, &mono, DIB_RGB_COLORS));
        set = GetPixel(memory, 5, 3) == BLACK && GetPixel(memory, 40, 3) == WHITE;
        SelectObject(memory, GetStockObject(BLACK_BRUSH));
    }
    if (stretched && set) {
        checks |= APP_GUI_GDIS_DIB_INTO_MONO;
    }
    DeleteDC(memory);
    DeleteObject(section);
}

/*
 * Colours made black and white as Windows 95 makes them (Q100MONO): a DIB
 * drawn into a monochrome DIB section by r + g + b, lime black and grey 127
 * white; into a monochrome bitmap of the device's by r + 2g + b, lime white
 * too; a DC's colours blitted into a monochrome section by r + 2g + b
 * whatever the source's background; and a 24-bit DIB section read at 1 bit
 * by the reading DC's background colour, orange black on white and white
 * on orange (Paint's monochrome save, SHOTSPA6).
 */
static void check_mono_rules(void)
{
    static const BITMAPINFOHEADER colour = {40, 4, 1, 1, 24, 0, 0, 0, 0, 0, 0};
    /* Lime, grey 127, orange, white: one bottom-up row of BGR. */
    static const unsigned char row[12] = {0x00, 0xFF, 0x00, 0x7F, 0x7F, 0x7F,
                                          0x40, 0x80, 0xFF, 0xFF, 0xFF, 0xFF};
    static const struct
    {
        BITMAPINFOHEADER header;
        unsigned long colors[2];
    } mono = {{40, 8, 1, 1, 1, 0, 0, 0, 0, 2, 0}, {0x000000UL, 0xFFFFFFUL}};
    struct
    {
        BITMAPINFOHEADER header;
        unsigned long colors[2];
    } read = {{40, 4, 1, 1, 1, 0, 0, 0, 0, 0, 0}, {0, 0}};
    unsigned char *mono_bits = 0;
    unsigned char *colour_bits = 0;
    unsigned char got[4] = {0, 0, 0, 0};
    void *memory;
    void *source;
    void *section;
    void *device;
    void *pictured;
    void *kept = 0;
    int section_right = 0;
    int device_right = 0;
    int blit_right = 0;
    int read_right = 0;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(source = CreateCompatibleDC(screen));
    CALL(section = CreateDIBSection(memory, &mono.header, DIB_RGB_COLORS, (void **) &mono_bits, 0,
                                    0));
    CALL(device = CreateCompatibleBitmap(memory, 8, 1));
    CALL(pictured = CreateDIBSection(source, &colour, DIB_RGB_COLORS, (void **) &colour_bits, 0,
                                     0));
    if (memory != 0 && source != 0 && section != 0 && device != 0 && pictured != 0 &&
        mono_bits != 0 && colour_bits != 0) {
        SelectObject(memory, section);
        CALL(StretchDIBits(memory, 0, 0, 4, 1, 0, 0, 4, 1, row, &colour, DIB_RGB_COLORS, SRCCOPY));
        section_right = GetPixel(memory, 0, 0) == BLACK && GetPixel(memory, 1, 0) == WHITE &&
                        GetPixel(memory, 2, 0) == WHITE && GetPixel(memory, 3, 0) == WHITE;

        SelectObject(memory, device);
        CALL(StretchDIBits(memory, 0, 0, 4, 1, 0, 0, 4, 1, row, &colour, DIB_RGB_COLORS, SRCCOPY));
        device_right = GetPixel(memory, 0, 0) == WHITE && GetPixel(memory, 1, 0) == WHITE &&
                       GetPixel(memory, 2, 0) == WHITE && GetPixel(memory, 3, 0) == WHITE;

        SelectObject(memory, section);
        PatBlt(memory, 0, 0, 8, 1, BLACKNESS);
        kept = SelectObject(source, pictured);
        SetDIBitsToDevice(source, 0, 0, 4, 1, 0, 0, 0, 1, row, &colour, DIB_RGB_COLORS);
        CALL(BitBlt(memory, 0, 0, 4, 1, source, 0, 0, SRCCOPY));
        blit_right = GetPixel(memory, 0, 0) == WHITE && GetPixel(memory, 1, 0) == WHITE &&
                     GetPixel(memory, 2, 0) == WHITE && GetPixel(memory, 3, 0) == WHITE;
        SelectObject(source, kept);

        CALL(GetDIBits(memory, pictured, 0, 1, got, &read, DIB_RGB_COLORS));
        read_right = got[0] == 0x10;
        SetBkColor(memory, RGB(0xFF, 0x80, 0x40));
        got[0] = 0;
        CALL(GetDIBits(memory, pictured, 0, 1, got, &read, DIB_RGB_COLORS));
        read_right = read_right && got[0] == 0x20;
    }
    if (section_right && device_right && blit_right && read_right) {
        checks |= APP_GUI_GDIS_MONO_RULES;
    }
    DeleteDC(source);
    DeleteDC(memory);
    DeleteObject(pictured);
    DeleteObject(device);
    DeleteObject(section);
}

/* A pixel of a bottom-up 640x480 24-bit DIB section, as its bytes hold it. */
static unsigned long section_pixel(const unsigned char *bits, long x, long y)
{
    const unsigned char *at = bits + (479 - y) * 1920L + x * 3L;

    return RGB(at[2], at[1], at[0]);
}

/*
 * A whole 640x480 DIB section, as Paint keeps its picture, filled by
 * ExtFloodFill, then a region over all its rows by FillRgn: each into the
 * program's own bytes, and each well inside the five seconds allowed. The
 * bytes are read in once a call; read once a part instead (each part
 * reading all of them), a whole fill took about 20 s.
 */
static void check_fill_section(void)
{
    static const BITMAPINFOHEADER header = {40, 640, 480, 1, 24, 0, 0, 0, 0, 0, 0};
    static const POINT wedge[3] = {{0, 0}, {640, 0}, {0, 480}};
    unsigned char *bits = 0;
    void *memory;
    void *section;
    void *red;
    void *blue;
    void *region;
    unsigned long start;
    unsigned long fill_ms;
    unsigned long region_ms;
    int filled = 0;
    int brushed = 0;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(section = CreateDIBSection(memory, &header, DIB_RGB_COLORS, (void **) &bits, 0, 0));
    CALL(red = CreateSolidBrush(RGB(0xFF, 0, 0)));
    CALL(blue = CreateSolidBrush(RGB(0, 0, 0xFF)));
    CALL(region = CreatePolygonRgn(wedge, 3, ALTERNATE));
    if (memory != 0 && section != 0 && bits != 0 && red != 0 && blue != 0 && region != 0) {
        SelectObject(memory, section);
        PatBlt(memory, 0, 0, 640, 480, WHITENESS);
        SelectObject(memory, red);
        start = GetTickCount();
        CALL(filled = ExtFloodFill(memory, 5, 5, WHITE, FLOODFILLSURFACE));
        fill_ms = GetTickCount() - start;
        filled = filled && section_pixel(bits, 0, 0) == RGB(0xFF, 0, 0) &&
                 section_pixel(bits, 639, 479) == RGB(0xFF, 0, 0);
        start = GetTickCount();
        CALL(brushed = FillRgn(memory, region, blue));
        region_ms = GetTickCount() - start;
        brushed = brushed && section_pixel(bits, 0, 0) == RGB(0, 0, 0xFF) &&
                  section_pixel(bits, 2, 470) == RGB(0, 0, 0xFF) &&
                  section_pixel(bits, 639, 479) == RGB(0xFF, 0, 0);
        if (filled && brushed && fill_ms < 5000 && region_ms < 5000) {
            checks |= APP_GUI_GDIS_FILL_SECTION;
        }
        SelectObject(memory, GetStockObject(BLACK_BRUSH));
    }
    DeleteObject(region);
    DeleteObject(blue);
    DeleteObject(red);
    DeleteDC(memory);
    DeleteObject(section);
}

/* How many pixels of the 640x480 section are white. */
static unsigned long section_whites(const unsigned char *bits)
{
    unsigned long whites = 0;

    for (long y = 0; y < 480; y++) {
        for (long x = 0; x < 640; x++) {
            whites += section_pixel(bits, x, y) == WHITE;
        }
    }

    return whites;
}

/*
 * Fills around what stands in the way, in a 640x480 DIB section as Paint
 * keeps its picture. Beside a line clear of every edge, every pixel but
 * the line's takes the brush, the side of the line away from the start as
 * well (Paint showed that side left white). From the top row of a comb, a
 * bar every eighth column down from row 1, every gap takes it: some 38,000
 * runs, each one painted. Each in good time.
 */
static void check_fill_around(void)
{
    static const BITMAPINFOHEADER header = {40, 640, 480, 1, 24, 0, 0, 0, 0, 0, 0};
    unsigned char *bits = 0;
    void *memory;
    void *section;
    void *red;
    unsigned long start;
    int filled = 0;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(section = CreateDIBSection(memory, &header, DIB_RGB_COLORS, (void **) &bits, 0, 0));
    CALL(red = CreateSolidBrush(RGB(0xFF, 0, 0)));
    if (memory != 0 && section != 0 && bits != 0 && red != 0) {
        SelectObject(memory, section);
        PatBlt(memory, 0, 0, 640, 480, WHITENESS);
        MoveToEx(memory, 200, 100, 0);
        LineTo(memory, 440, 380);
        SelectObject(memory, red);
        start = GetTickCount();
        CALL(filled = ExtFloodFill(memory, 100, 240, WHITE, FLOODFILLSURFACE));
        if (filled && GetTickCount() - start < 5000 && section_whites(bits) == 0 &&
            section_pixel(bits, 500, 240) == RGB(0xFF, 0, 0) &&
            section_pixel(bits, 320, 240) == BLACK) {
            checks |= APP_GUI_GDIS_FILL_AROUND;
        }

        SelectObject(memory, GetStockObject(BLACK_BRUSH));
        PatBlt(memory, 0, 0, 640, 480, WHITENESS);
        for (long x = 7; x < 640; x += 8) {
            PatBlt(memory, x, 1, 1, 479, BLACKNESS);
        }
        SelectObject(memory, red);
        start = GetTickCount();
        CALL(filled = ExtFloodFill(memory, 0, 0, WHITE, FLOODFILLSURFACE));
        if (filled && GetTickCount() - start < 5000 && section_whites(bits) == 0 &&
            section_pixel(bits, 7, 0) == RGB(0xFF, 0, 0) &&
            section_pixel(bits, 638, 479) == RGB(0xFF, 0, 0) &&
            section_pixel(bits, 639, 479) == BLACK) {
            checks |= APP_GUI_GDIS_FILL_COMB;
        }
        SelectObject(memory, GetStockObject(BLACK_BRUSH));
    }
    DeleteObject(red);
    DeleteDC(memory);
    DeleteObject(section);
}

void mainCRTStartup(void)
{
    CALL(screen = GetDC(0));

    check_fill_section();
    check_fill_around();
    check_display_dc();
    check_dib_into_mono();
    check_mono_rules();

    check_enum_fonts();

    check_mapping();
    check_text_space();

    check_ext_pen();
    check_arc_direction();
    check_stubs();

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_GDIS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
