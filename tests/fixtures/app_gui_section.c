/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A 640x480 24-bit DIB section, as Paint keeps its picture, kept in step with
 * the program's own bytes at less cost (ADR-253):
 *   /cost   a fixed run of calls, whose reads and writes of the bytes the
 *           test kernel counts;
 *   (none)  every drawing call, each on the section and on a bitmap of the
 *           screen's depth: the section's bytes have to hold all of the
 *           drawing, as the other bitmap's read out whole does; then what the
 *           program writes in its bytes, seen by the next call however the
 *           bytes were changed: after a read, after a drawing, around a
 *           change of the page's protection, through a call that runs the
 *           program's code; and an 8-bit section's colour table.
 * It reports through its exit status (ADR-029).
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

typedef struct
{
    BITMAPINFOHEADER bmiHeader;
    unsigned char bmiColors[256 * 4];
} BITMAPINFO256;

typedef int(__stdcall *GRAYSTRINGPROC)(void *hdc, long lpData, int cchData);

__declspec(dllimport) const char *__stdcall GetCommandLineA(void);
__declspec(dllimport) int __stdcall VirtualProtect(void *lpAddress, unsigned long dwSize,
                                                   unsigned long flNewProtect,
                                                   unsigned long *lpflOldProtect);
__declspec(dllimport) int __stdcall GrayStringA(void *hDC, void *hBrush, GRAYSTRINGPROC lpOutputFunc,
                                                long lpData, int nCount, int X, int Y, int nWidth,
                                                int nHeight);
__declspec(dllimport) unsigned int __stdcall SetDIBColorTable(void *hdc, unsigned int uStartIndex,
                                                              unsigned int cEntries,
                                                              const unsigned char *pColors);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall FrameRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall InvertRect(void *hDC, const RECT *lprc);
__declspec(dllimport) int __stdcall DrawFocusRect(void *hDC, const RECT *lprc);
__declspec(dllimport) int __stdcall DrawEdge(void *hdc, RECT *qrc, unsigned int edge,
                                             unsigned int grfFlags);
__declspec(dllimport) int __stdcall DrawTextA(void *hDC, const char *lpString, int nCount,
                                              RECT *lpRect, unsigned int uFormat);
__declspec(dllimport) void *__stdcall LoadIconA(void *hInstance, const char *lpIconName);
__declspec(dllimport) int __stdcall DrawIconEx(void *hdc, int xLeft, int yTop, void *hIcon,
                                               int cxWidth, int cyWidth, unsigned int istepIfAniCur,
                                               void *hbrFlickerFreeDraw, unsigned int diFlags);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const BITMAPINFOHEADER *pbmi,
                                                       unsigned int iUsage, void **ppvBits,
                                                       void *hSection, unsigned long dwOffset);
__declspec(dllimport) int __stdcall GetDIBits(void *hdc, void *hbmp, unsigned int uStartScan,
                                              unsigned int cScanLines, void *lpvBits,
                                              BITMAPINFOHEADER *lpbi, unsigned int uUsage);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateHatchBrush(int fnStyle, unsigned long clrref);
__declspec(dllimport) void *__stdcall CreateFontA(int nHeight, int nWidth, int nEscapement,
                                                 int nOrientation, int fnWeight,
                                                 unsigned long fdwItalic, unsigned long fdwUnderline,
                                                 unsigned long fdwStrikeOut,
                                                 unsigned long fdwCharSet,
                                                 unsigned long fdwOutputPrecision,
                                                 unsigned long fdwClipPrecision,
                                                 unsigned long fdwQuality,
                                                 unsigned long fdwPitchAndFamily,
                                                 const char *lpszFace);
__declspec(dllimport) int __stdcall SetBkMode(void *hdc, int iBkMode);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall Ellipse(void *hdc, int nLeftRect, int nTopRect,
                                            int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall RoundRect(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect, int nWidth,
                                              int nHeight);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall Polyline(void *hdc, const POINT *lppt, int cPoints);
__declspec(dllimport) int __stdcall PolyBezier(void *hdc, const POINT *lppt, unsigned long cPoints);
__declspec(dllimport) int __stdcall Arc(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                        int nBottomRect, int nXStartArc, int nYStartArc,
                                        int nXEndArc, int nYEndArc);
__declspec(dllimport) int __stdcall TextOutA(void *hdc, int nXStart, int nYStart,
                                             const char *lpString, int cbString);
__declspec(dllimport) int __stdcall ExtTextOutA(void *hdc, int X, int Y, unsigned int fuOptions,
                                                const RECT *lprc, const char *lpString,
                                                unsigned int cbCount, const int *lpDx);

#define DIB_RGB_COLORS 0
#define WHITENESS 0x00FF0062UL
#define SRCCOPY 0x00CC0020UL
#define PS_SOLID 0
#define HS_DIAGCROSS 5
#define TRANSPARENT 1
#define OPAQUE 2
#define ETO_OPAQUE 0x0002
#define BLACK_BRUSH 4
#define EDGE_RAISED 0x0005
#define BF_RECT 0x000F
#define BF_MIDDLE 0x0800
#define BF_ADJUST 0x2000
#define DT_LEFT 0x0000
#define DI_NORMAL 0x0003
#define FW_BOLD 700
#define IDI_APPLICATION ((const char *) 32512)
#define PAGE_READONLY 0x02UL
#define PAGE_READWRITE 0x04UL
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define WHITE RGB(0xFF, 0xFF, 0xFF)
#define BLACK RGB(0, 0, 0)

#define WIDTH 640
#define HEIGHT 480
#define STRIDE (WIDTH * 3)
#define PICTURE_BYTES (STRIDE * HEIGHT)

/* How many drawing calls the sweep makes, each on both bitmaps. */
#define PRIMITIVES 19

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static const BITMAPINFOHEADER header = {40, WIDTH, HEIGHT, 1, 24, 0, 0, 0, 0, 0, 0};

static void *screen;
static void *canvas;
static void *section;
static unsigned char *bits;

/* The other bitmap's pixels, read out at the section's depth and layout. */
static unsigned char reference[PICTURE_BYTES];

static unsigned long pixel_of(const unsigned char *picture, long x, long y)
{
    const unsigned char *at = picture + (HEIGHT - 1 - y) * (long) STRIDE + x * 3L;

    return RGB(at[2], at[1], at[0]);
}

static void set_pixel_of(unsigned char *picture, long x, long y, unsigned long colour)
{
    unsigned char *at = picture + (HEIGHT - 1 - y) * (long) STRIDE + x * 3L;

    at[0] = (unsigned char) (colour >> 16);
    at[1] = (unsigned char) (colour >> 8);
    at[2] = (unsigned char) colour;
}

static int asked_for(const char *word)
{
    const char *line = GetCommandLineA();

    for (; *line != 0; line++) {
        int index = 0;

        while (word[index] != 0 && line[index] == word[index]) {
            index++;
        }
        if (word[index] == 0) {
            return 1;
        }
    }

    return 0;
}

static int section_open(void)
{
    CALL(canvas = CreateCompatibleDC(screen));
    CALL(section = CreateDIBSection(canvas, &header, DIB_RGB_COLORS, (void **) &bits, 0, 0));
    if (canvas == 0 || section == 0 || bits == 0) {
        return 0;
    }
    SelectObject(canvas, section);

    return 1;
}

static void section_close(void)
{
    SelectObject(canvas, GetStockObject(BLACK_BRUSH));
    DeleteDC(canvas);
    DeleteObject(section);
}

/*
 * The run the test kernel counts: the section whitened, read, shown, drawn on
 * a point at a time, then written by the program and read again. Every call
 * read all of it in and the drawing calls wrote all of it back, about 20,000
 * and 5,300 rows; now only what the program wrote is read, and only what a
 * call drew is written.
 */
static void run_cost(void)
{
    int white;
    int lines = 1;
    int set = 1;
    int i;

    PatBlt(canvas, 0, 0, WIDTH, HEIGHT, WHITENESS);
    white = pixel_of(bits, 0, 0) == WHITE && pixel_of(bits, 639, 479) == WHITE &&
            pixel_of(bits, 320, 240) == WHITE;
    for (i = 0; i < 10; i++) {
        white = white && GetPixel(canvas, 30 * i, 20 * i) == WHITE;
    }
    if (white) {
        checks |= APP_GUI_SECTION_WHITE;
    }
    for (i = 0; i < 10; i++) {
        CALL(BitBlt(screen, 0, 0, 64, 48, canvas, 0, 0, SRCCOPY));
    }
    SelectObject(canvas, GetStockObject(7 /* BLACK_PEN */));
    for (i = 0; i < 10; i++) {
        MoveToEx(canvas, 100, 40 * i + 10, 0);
        LineTo(canvas, 140, 40 * i + 10);
    }
    for (i = 0; i < 10; i++) {
        lines = lines && pixel_of(bits, 120, 40 * i + 10) == BLACK &&
                pixel_of(bits, 120, 40 * i + 11) == WHITE && pixel_of(bits, 150, 40 * i + 10) == WHITE;
    }
    if (lines) {
        checks |= APP_GUI_SECTION_LINES;
    }
    for (i = 0; i < 10; i++) {
        SetPixel(canvas, 400 + i, 300, RGB(0, 0, 0xFF));
    }
    for (i = 0; i < 10; i++) {
        set = set && pixel_of(bits, 400 + i, 300) == RGB(0, 0, 0xFF);
    }
    if (set && pixel_of(bits, 410, 300) == WHITE) {
        checks |= APP_GUI_SECTION_SET;
    }
    set_pixel_of(bits, 300, 200, RGB(0xFF, 0, 0));
    if (GetPixel(canvas, 300, 200) == RGB(0xFF, 0, 0) && GetPixel(canvas, 301, 200) == WHITE) {
        checks |= APP_GUI_SECTION_SEEN;
    }
}

static void draw_primitive(void *dc, int which)
{
    static const POINT star[5] = {{100, 10}, {130, 90}, {60, 40}, {140, 40}, {70, 90}};
    static const POINT zigzag[6] = {{200, 300}, {240, 360}, {280, 300}, {320, 360}, {360, 300},
                                    {400, 360}};
    static const POINT curve[4] = {{420, 200}, {520, 120}, {560, 300}, {630, 220}};
    RECT rect;
    void *pen = 0;
    void *brush = 0;
    void *font = 0;
    void *old_pen = 0;
    void *old_brush = 0;
    void *old_font = 0;

    switch (which) {
    case 0:
        CALL(pen = CreatePen(PS_SOLID, 9, RGB(0xFF, 0, 0)));
        old_pen = SelectObject(dc, pen);
        MoveToEx(dc, 100, 100, 0);
        CALL(LineTo(dc, 300, 180));
        break;
    case 1:
        CALL(pen = CreatePen(PS_SOLID, 5, RGB(0, 0, 0xFF)));
        CALL(brush = CreateSolidBrush(RGB(0, 0x80, 0)));
        old_pen = SelectObject(dc, pen);
        old_brush = SelectObject(dc, brush);
        CALL(Rectangle(dc, 50, 250, 200, 330));
        break;
    case 2:
        CALL(pen = CreatePen(PS_SOLID, 3, RGB(0x80, 0, 0x80)));
        CALL(brush = CreateSolidBrush(RGB(0xFF, 0xFF, 0)));
        old_pen = SelectObject(dc, pen);
        old_brush = SelectObject(dc, brush);
        CALL(Ellipse(dc, 220, 250, 420, 400));
        break;
    case 3:
        CALL(pen = CreatePen(PS_SOLID, 4, RGB(0, 0, 0)));
        old_pen = SelectObject(dc, pen);
        CALL(RoundRect(dc, 430, 40, 600, 160, 40, 30));
        break;
    case 4:
        CALL(brush = CreateSolidBrush(RGB(0, 0xFF, 0xFF)));
        old_brush = SelectObject(dc, brush);
        CALL(Polygon(dc, star, 5));
        break;
    case 5:
        CALL(pen = CreatePen(PS_SOLID, 7, RGB(0x80, 0x80, 0)));
        old_pen = SelectObject(dc, pen);
        CALL(Polyline(dc, zigzag, 6));
        break;
    case 6:
        CALL(pen = CreatePen(PS_SOLID, 2, RGB(0xFF, 0, 0xFF)));
        old_pen = SelectObject(dc, pen);
        CALL(PolyBezier(dc, curve, 4));
        break;
    case 7:
        CALL(pen = CreatePen(PS_SOLID, 3, RGB(0, 0, 0x80)));
        old_pen = SelectObject(dc, pen);
        CALL(Arc(dc, 300, 300, 500, 460, 500, 380, 300, 380));
        break;
    case 8:
        SetBkMode(dc, OPAQUE);
        SetBkColor(dc, RGB(0xFF, 0xFF, 0));
        CALL(TextOutA(dc, 20, 20, "Forever95", 9));
        break;
    case 9:
        CALL(font = CreateFontA(-20, 0, 0, 0, FW_BOLD, 1, 1, 0, 0, 0, 0, 0, 0, "MS Sans Serif"));
        old_font = SelectObject(dc, font);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, RGB(0, 0, 0xFF));
        CALL(TextOutA(dc, 300, 20, "Italic WWW", 10));
        break;
    case 10:
        rect.left = 20;
        rect.top = 400;
        rect.right = 200;
        rect.bottom = 440;
        SetBkColor(dc, RGB(0xC0, 0xC0, 0xC0));
        CALL(ExtTextOutA(dc, 30, 410, ETO_OPAQUE, &rect, "opaque", 6, 0));
        break;
    case 11:
        rect.left = 450;
        rect.top = 300;
        rect.right = 620;
        rect.bottom = 380;
        CALL(brush = CreateHatchBrush(HS_DIAGCROSS, RGB(0, 0x80, 0x80)));
        CALL(FillRect(dc, &rect, brush));
        break;
    case 12:
        rect.left = 10;
        rect.top = 150;
        rect.right = 90;
        rect.bottom = 230;
        CALL(DrawEdge(dc, &rect, EDGE_RAISED, BF_RECT | BF_ADJUST | BF_MIDDLE));
        break;
    case 13:
        rect.left = 150;
        rect.top = 200;
        rect.right = 260;
        rect.bottom = 240;
        CALL(brush = CreateSolidBrush(RGB(0xFF, 0x80, 0)));
        CALL(FrameRect(dc, &rect, brush));
        break;
    case 14:
        rect.left = 0;
        rect.top = 0;
        rect.right = 60;
        rect.bottom = 60;
        CALL(InvertRect(dc, &rect));
        break;
    case 15:
        rect.left = 500;
        rect.top = 170;
        rect.right = 600;
        rect.bottom = 200;
        CALL(DrawFocusRect(dc, &rect));
        break;
    case 16:
        CALL(DrawIconEx(dc, 560, 420, LoadIconA(0, IDI_APPLICATION), 32, 32, 0, 0, DI_NORMAL));
        break;
    case 17:
        CALL(SetPixel(dc, 5, 470, RGB(0xFF, 0, 0)));
        CALL(SetPixel(dc, 635, 5, RGB(0, 0xFF, 0)));
        CALL(SetPixel(dc, 320, 240, RGB(0, 0, 0xFF)));
        break;
    default:
        rect.left = 250;
        rect.top = 200;
        rect.right = 420;
        rect.bottom = 260;
        SetBkMode(dc, TRANSPARENT);
        CALL(DrawTextA(dc, "Hello\nWorld", -1, &rect, DT_LEFT));
        break;
    }

    if (old_pen != 0) {
        SelectObject(dc, old_pen);
    }
    if (old_brush != 0) {
        SelectObject(dc, old_brush);
    }
    if (old_font != 0) {
        SelectObject(dc, old_font);
    }
    SetBkMode(dc, OPAQUE);
    SetBkColor(dc, WHITE);
    SetTextColor(dc, BLACK);
    if (pen != 0) {
        DeleteObject(pen);
    }
    if (brush != 0) {
        DeleteObject(brush);
    }
    if (font != 0) {
        DeleteObject(font);
    }
}

/*
 * What the program writes in the section's bytes shows at the next call,
 * however its pages were used since: ten times after a read; after a line
 * drawn on the same page; after its page was made read-only and writable
 * again, which takes the processor's marks off it.
 */
static void run_writes(void)
{
    unsigned long old;
    int seen = 1;
    int i;

    PatBlt(canvas, 0, 0, WIDTH, HEIGHT, WHITENESS);
    for (i = 0; i < 10; i++) {
        unsigned long colour = RGB(10 * i, 255 - 10 * i, 5 * i);

        (void) GetPixel(canvas, 10 + i, 10);
        set_pixel_of(bits, 10 + i, 10, colour);
        seen = seen && GetPixel(canvas, 10 + i, 10) == colour;
    }
    if (seen) {
        checks |= APP_GUI_SECTION_LOOP;
    }

    SelectObject(canvas, GetStockObject(7 /* BLACK_PEN */));
    MoveToEx(canvas, 0, 100, 0);
    LineTo(canvas, 50, 100);
    set_pixel_of(bits, 60, 100, RGB(0xFF, 0, 0));
    if (GetPixel(canvas, 60, 100) == RGB(0xFF, 0, 0) && GetPixel(canvas, 25, 100) == BLACK) {
        checks |= APP_GUI_SECTION_AFTER_DRAW;
    }

    set_pixel_of(bits, 200, 300, RGB(0, 0xFF, 0));
    {
        unsigned long at = (unsigned long) (bits + (HEIGHT - 1 - 300) * (long) STRIDE + 200 * 3L);
        void *page = (void *) (at & ~0xFFFUL);

        if (VirtualProtect(page, 4096, PAGE_READONLY, &old) &&
            VirtualProtect(page, 4096, PAGE_READWRITE, &old) &&
            GetPixel(canvas, 200, 300) == RGB(0, 0xFF, 0)) {
            checks |= APP_GUI_SECTION_PROTECT;
        }
    }
}

/* GrayStringA calls the program while it draws: it writes the section's bytes meanwhile. */
static int __stdcall gray_output(void *hdc, long lpData, int cchData)
{
    (void) lpData;
    (void) cchData;
    set_pixel_of(bits, 600, 450, RGB(0xFF, 0xFF, 0));
    TextOutA(hdc, 0, 0, "Gray", 4);

    return 1;
}

static void run_gray(void)
{
    PatBlt(canvas, 0, 0, WIDTH, HEIGHT, WHITENESS);
    (void) GetPixel(canvas, 600, 450);
    CALL(GrayStringA(canvas, 0, gray_output, 0, 4, 20, 20, 60, 20));
    if (GetPixel(canvas, 600, 450) == RGB(0xFF, 0xFF, 0) && GetPixel(canvas, 601, 450) == WHITE) {
        checks |= APP_GUI_SECTION_GRAY;
    }
}

/*
 * An 8-bit section's bytes start as index 0, its table's first colour, not
 * black; and every byte stands for its new colour once the table changes.
 */
static void run_table(void)
{
    static BITMAPINFO256 info;
    static const unsigned char blue[4] = {0xFF, 0, 0, 0};
    unsigned char *index_bits = 0;
    void *dc;
    void *eight;

    info.bmiHeader = header;
    info.bmiHeader.biBitCount = 8;
    info.bmiHeader.biClrUsed = 256;
    info.bmiColors[0] = 0;
    info.bmiColors[1] = 0;
    info.bmiColors[2] = 0xFF;
    CALL(dc = CreateCompatibleDC(screen));
    CALL(eight = CreateDIBSection(dc, &info.bmiHeader, DIB_RGB_COLORS, (void **) &index_bits, 0, 0));
    if (dc == 0 || eight == 0 || index_bits == 0) {
        return;
    }
    SelectObject(dc, eight);
    if (GetPixel(dc, 5, 5) == RGB(0xFF, 0, 0)) {
        checks |= APP_GUI_SECTION_TABLE0;
    }
    if (SetDIBColorTable(dc, 0, 1, blue) == 1 && GetPixel(dc, 5, 5) == RGB(0, 0, 0xFF)) {
        checks |= APP_GUI_SECTION_TABLE_CHANGE;
    }
    SelectObject(dc, GetStockObject(BLACK_BRUSH));
    DeleteDC(dc);
    DeleteObject(eight);
}

/*
 * A section of 16 colours read back at its own depth: the colours it was made
 * with, black for those it was not given, and each index as it was written,
 * also where two of them have the same colour; from the picture's top when
 * that is asked for, though the section runs from its bottom.
 */
static void run_own_colours(void)
{
    static BITMAPINFO256 info;
    static BITMAPINFO256 asked;
    static const unsigned char colours[12] = {0x11, 0x22, 0x33, 0, 0xEE, 0xDD, 0xCC, 0, 0x11, 0x22, 0x33, 0};
    static unsigned char back[4 * HEIGHT];
    unsigned char *index_bits = 0;
    void *four;
    int right = 1;
    int at;

    info.bmiHeader = header;
    info.bmiHeader.biWidth = 8;
    info.bmiHeader.biBitCount = 4;
    info.bmiHeader.biClrUsed = 3;
    asked.bmiHeader = info.bmiHeader;
    asked.bmiHeader.biHeight = -HEIGHT;
    asked.bmiHeader.biClrUsed = 0;
    for (at = 0; at < 12; at++) {
        info.bmiColors[at] = colours[at];
    }
    for (at = 0; at < 64; at++) {
        asked.bmiColors[at] = 0x77;
    }
    CALL(four = CreateDIBSection(screen, &info.bmiHeader, DIB_RGB_COLORS, (void **) &index_bits, 0, 0));
    if (four == 0 || index_bits == 0) {
        return;
    }
    for (at = 0; at < 4 * HEIGHT; at++) {
        index_bits[at] = (unsigned char) (at < 4 ? 0x20 : 0x12);
    }
    CALL(at = GetDIBits(screen, four, 0, HEIGHT, back, &asked, DIB_RGB_COLORS));
    right = at == HEIGHT;
    for (at = 0; at < 64; at++) {
        right = right && asked.bmiColors[at] == (at < 12 ? colours[at] : 0);
    }
    for (at = 0; at < 4 * HEIGHT; at++) {
        right = right && back[at] == (at >= 4 * (HEIGHT - 1) ? 0x20 : 0x12);
    }
    if (right) {
        checks |= APP_GUI_SECTION_OWN_COLOURS;
    }
    DeleteObject(four);
}

/*
 * Each drawing call on the section and on a bitmap of the screen's depth,
 * then the section's bytes against the other's read out whole: what a call
 * drew outside what it wrote back would be missing from the bytes.
 */
static void run_sweep(void)
{
    BITMAPINFOHEADER asked = header;
    void *other_dc;
    void *other;
    void *kept;
    int same = 1;
    int which;

    CALL(other_dc = CreateCompatibleDC(screen));
    CALL(other = CreateCompatibleBitmap(screen, WIDTH, HEIGHT));
    if (other_dc == 0 || other == 0) {
        return;
    }
    for (which = 0; which < PRIMITIVES && same; which++) {
        long at;

        kept = SelectObject(other_dc, other);
        PatBlt(canvas, 0, 0, WIDTH, HEIGHT, WHITENESS);
        PatBlt(other_dc, 0, 0, WIDTH, HEIGHT, WHITENESS);
        draw_primitive(canvas, which);
        draw_primitive(other_dc, which);
        SelectObject(other_dc, kept);
        CALL(GetDIBits(screen, other, 0, HEIGHT, reference, &asked, DIB_RGB_COLORS));
        for (at = 0; at < PICTURE_BYTES; at++) {
            if (bits[at] != reference[at]) {
                same = 0;
                break;
            }
        }
    }
    if (same) {
        checks |= APP_GUI_SECTION_SWEEP;
    }
    DeleteDC(other_dc);
    DeleteObject(other);
}

void mainCRTStartup(void)
{
    CALL(screen = GetDC(0));

    if (screen != 0 && section_open()) {
        if (asked_for("/cost")) {
            run_cost();
        } else {
            run_sweep();
            run_writes();
            run_gray();
            run_table();
            run_own_colours();
        }
        section_close();
    }

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_SECTION_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
