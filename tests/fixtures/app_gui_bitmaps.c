/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Bitmaps and memory DCs as a program uses them: drawn into, blitted onto a
 * window and onto themselves, stretched, DIB sections written through their
 * own bits and through GDI, DIBs read and written, pattern and hatch brushes,
 * a palette, and the rules on selecting and deleting. It leaves a DC, a
 * bitmap and a DIB section behind, which its end must give back. One bit per
 * rule that held, with the app_checks signature (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned long style;
    void *lpfnWndProc;
    int cbClsExtra;
    int cbWndExtra;
    void *hInstance;
    void *hIcon;
    void *hCursor;
    void *hbrBackground;
    const char *lpszMenuName;
    const char *lpszClassName;
} WNDCLASSA;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

typedef struct
{
    long x;
    long y;
} POINT;

typedef struct
{
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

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
    BITMAPINFOHEADER header;
    unsigned long colors[256];
} BITMAPINFO;

typedef struct
{
    BITMAP dsBm;
    BITMAPINFOHEADER dsBmih;
    unsigned long dsBitfields[3];
    void *dshSection;
    unsigned long dsOffset;
} DIBSECTION;

typedef long(__stdcall *WNDPROC)(void *, unsigned int, unsigned int, long);

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                     const char *lpClassName,
                                                     const char *lpWindowName,
                                                     unsigned long dwStyle, int X, int Y,
                                                     int nWidth, int nHeight, void *hWndParent,
                                                     void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall ShowWindow(void *hWnd, int nCmdShow);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall DrawFrameControl(void *hdc, RECT *lprc, unsigned int uType,
                                                      unsigned int uState);

__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateBitmap(int nWidth, int nHeight, unsigned int cPlanes,
                                                  unsigned int cBitsPerPel, const void *lpvBits);
__declspec(dllimport) void *__stdcall CreateDIBSection(void *hdc, const void *pbmi,
                                                      unsigned int iUsage, void **ppvBits,
                                                      void *hSection, unsigned long dwOffset);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) unsigned long __stdcall GetObjectType(void *h);
__declspec(dllimport) void *__stdcall GetCurrentObject(void *hdc, unsigned int uObjectType);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall StretchBlt(void *hdcDest, int nXOriginDest, int nYOriginDest,
                                               int nWidthDest, int nHeightDest, void *hdcSrc,
                                               int nXOriginSrc, int nYOriginSrc, int nWidthSrc,
                                               int nHeightSrc, unsigned long dwRop);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) long __stdcall GetBitmapBits(void *hbmp, long cbBuffer, void *lpvBits);
__declspec(dllimport) long __stdcall SetBitmapBits(void *hbmp, unsigned long cBytes,
                                                   const void *lpBits);
__declspec(dllimport) int __stdcall ExcludeClipRect(void *hdc, int nLeftRect, int nTopRect,
                                                    int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall GdiFlush(void);
__declspec(dllimport) unsigned int __stdcall SetDIBColorTable(void *hdc, unsigned int uStartIndex,
                                                              unsigned int cEntries,
                                                              const void *pColors);
__declspec(dllimport) int __stdcall GetDIBits(void *hdc, void *hbmp, unsigned int uStartScan,
                                              unsigned int cScanLines, void *lpvBits, void *lpbi,
                                              unsigned int uUsage);
__declspec(dllimport) int __stdcall SetDIBits(void *hdc, void *hbmp, unsigned int uStartScan,
                                              unsigned int cScanLines, const void *lpvBits,
                                              const void *lpbmi, unsigned int fuColorUse);
__declspec(dllimport) int __stdcall SetDIBitsToDevice(void *hdc, int XDest, int YDest,
                                                      unsigned long dwWidth,
                                                      unsigned long dwHeight, int XSrc, int YSrc,
                                                      unsigned int uStartScan,
                                                      unsigned int cScanLines, const void *lpvBits,
                                                      const void *lpbmi, unsigned int fuColorUse);
__declspec(dllimport) int __stdcall StretchDIBits(void *hdc, int XDest, int YDest, int nDestWidth,
                                                  int nDestHeight, int XSrc, int YSrc,
                                                  int nSrcWidth, int nSrcHeight,
                                                  const void *lpBits, const void *lpBitsInfo,
                                                  unsigned int iUsage, unsigned long dwRop);
__declspec(dllimport) void *__stdcall CreatePatternBrush(void *hbmp);
__declspec(dllimport) void *__stdcall CreateHatchBrush(int fnStyle, unsigned long clrref);
__declspec(dllimport) int __stdcall SetBrushOrgEx(void *hdc, int nXOrg, int nYOrg, POINT *lppt);
__declspec(dllimport) int __stdcall GetBrushOrgEx(void *hdc, POINT *lppt);
__declspec(dllimport) int __stdcall UnrealizeObject(void *hgdiobj);
__declspec(dllimport) void *__stdcall CreateHalftonePalette(void *hdc);
__declspec(dllimport) unsigned int __stdcall GetPaletteEntries(void *hpal, unsigned int start,
                                                               unsigned int count,
                                                               void *lppe);
__declspec(dllimport) void *__stdcall SelectPalette(void *hdc, void *hpal, int bForceBackground);
__declspec(dllimport) unsigned int __stdcall RealizePalette(void *hdc);
__declspec(dllimport) unsigned long __stdcall GetNearestColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);

#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define SW_SHOW 5
#define COLOR_WINDOW 5
#define OBJ_PAL 5
#define OBJ_BITMAP 7
#define DEFAULT_PALETTE 15
#define BLACK_PEN 7
#define WHITE_BRUSH 0
#define HS_CROSS 4
#define DIB_RGB_COLORS 0
#define DFC_BUTTON 4
#define DFCS_BUTTONCHECK 0
#define SRCCOPY 0x00CC0020UL
#define SRCAND 0x008800C6UL
#define DSTINVERT 0x00550009UL
#define PATCOPY 0x00F00021UL
#define WHITENESS 0x00FF0062UL
#define BLACKNESS 0x00000042UL
#define CLR_INVALID 0xFFFFFFFFUL

#define RED 0x000000FFUL
#define BLUE 0x00FF0000UL
#define WHITE 0x00FFFFFFUL
#define BLACK 0x00000000UL
#define ODD 0x00123456UL
#define YELLOW 0x0000FFFFUL

/* Red in the tables a bitmap of the screen is read with at 8 bits a pixel and at 4. */
#define RED_OF_8 0xE0
#define RED_OF_4 9

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;
static void *colour_bitmap;
static BITMAPINFO info;

static void header(long width, long height, unsigned short bits)
{
    unsigned char *bytes = (unsigned char *) &info;
    unsigned long index;

    for (index = 0; index < sizeof(info); index++) {
        bytes[index] = 0;
    }
    info.header.biSize = sizeof(BITMAPINFOHEADER);
    info.header.biWidth = width;
    info.header.biHeight = height;
    info.header.biPlanes = 1;
    info.header.biBitCount = bits;
}

/* A memory DC: OBJ_MEMDC, starting with the 1x1 mono bitmap every one shares. */
static unsigned long check_memory_dc(void)
{
    BITMAP shape;
    void *dc;
    void *other;
    void *own;
    int got;
    int deleted[2];
    unsigned long types[3];

    CALL(dc = CreateCompatibleDC(0));
    CALL(other = CreateCompatibleDC(screen));
    CALL(own = GetCurrentObject(dc, OBJ_BITMAP));
    CALL(got = GetObjectA(own, sizeof(shape), &shape));
    CALL(types[0] = GetObjectType(dc));
    CALL(types[1] = GetObjectType(screen));
    int shared = GetCurrentObject(other, OBJ_BITMAP) == own;
    CALL(deleted[0] = DeleteDC(other));
    CALL(deleted[1] = DeleteDC(screen));
    CALL(types[2] = GetObjectType(other));
    DeleteDC(dc);

    return dc != 0 && other != 0 && got == 24 && shape.bmWidth == 1 && shape.bmHeight == 1 &&
                   shape.bmBitsPixel == 1 && shape.bmWidthBytes == 2 && types[0] == 10 &&
                   types[1] == 3 && shared && deleted[0] && !deleted[1] && types[2] == 0
               ? APP_GUI_BITMAPS_MEMORY_DC
               : 0;
}

/* The screen's depth, "PR" and WORD rows; mono bits round trip; zero and negative sizes. */
static unsigned long check_create(void)
{
    static const unsigned char mono_bits[4] = {0xF0, 0x0F, 0xAA, 0x55};
    unsigned char read[8] = {0, 0, 0, 0, 0, 0, 0, 0};
    unsigned char short_read[4] = {0, 0, 0, 0x77};
    BITMAP shape;
    void *dc = CreateCompatibleDC(screen);
    void *mono;
    void *from_dc;
    void *zero;
    void *negative;
    void *odd_depth;
    long bytes;
    long short_bytes;
    int got;
    int mono_depth = 0;

    CALL(colour_bitmap = CreateCompatibleBitmap(screen, 10, 8));
    CALL(got = GetObjectA(colour_bitmap, sizeof(shape), &shape));
    CALL(from_dc = CreateCompatibleBitmap(dc, 10, 8));
    if (from_dc != 0 && GetObjectA(from_dc, sizeof(BITMAP), &shape) == 24 && shape.bmBitsPixel == 1) {
        mono_depth = 1;
    }
    GetObjectA(colour_bitmap, sizeof(shape), &shape);
    CALL(zero = CreateCompatibleBitmap(screen, 0, 0));
    CALL(negative = CreateCompatibleBitmap(screen, -1, 4));
    CALL(mono = CreateBitmap(16, 2, 1, 1, mono_bits));
    CALL(bytes = GetBitmapBits(mono, sizeof(read), read));
    /* A buffer shorter than the bitmap gets only what it has room for. */
    CALL(short_bytes = GetBitmapBits(mono, 3, short_read));
    CALL(odd_depth = CreateBitmap(5, 5, 1, 7, 0));

    int fine = got == 24 && shape.bmType == 0x5250 && shape.bmWidth == 10 &&
               shape.bmHeight == 8 && shape.bmWidthBytes == 40 && shape.bmBitsPixel == 32 &&
               mono_depth && zero == GetCurrentObject(dc, OBJ_BITMAP) && negative == 0 &&
               bytes == 4 && read[0] == 0xF0 && read[1] == 0x0F && read[2] == 0xAA &&
               read[3] == 0x55 && read[4] == 0 && short_bytes == 3 && short_read[2] == 0xAA &&
               short_read[3] == 0x77 && odd_depth == 0;

    DeleteObject(from_dc);
    DeleteObject(mono);
    DeleteDC(dc);

    return fine ? APP_GUI_BITMAPS_CREATE : 0;
}

/* FillRect, Rectangle and SetPixel into a bitmap; a mono one keeps black and white only. */
static unsigned long check_draw(void *dc)
{
    RECT whole = {0, 0, 10, 8};
    void *red = CreateSolidBrush(RED);
    void *mono = CreateBitmap(4, 4, 1, 1, 0);
    void *mono_dc = CreateCompatibleDC(screen);
    unsigned long pixels[6];
    unsigned long set[3];
    int filled;

    SelectObject(dc, colour_bitmap);
    CALL(filled = FillRect(dc, &whole, red));
    SelectObject(dc, GetStockObject(BLACK_PEN));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    Rectangle(dc, 1, 1, 5, 5);
    CALL(set[0] = SetPixel(dc, 7, 6, ODD));
    CALL(pixels[0] = GetPixel(dc, 9, 7));
    CALL(pixels[1] = GetPixel(dc, 10, 0));
    CALL(pixels[2] = GetPixel(dc, 1, 1));
    CALL(pixels[3] = GetPixel(dc, 2, 2));
    CALL(pixels[4] = GetPixel(dc, 7, 6));

    SelectObject(mono_dc, mono);
    CALL(set[1] = SetPixel(mono_dc, 0, 0, 0x00A0A0A0UL));
    CALL(set[2] = SetPixel(mono_dc, 1, 0, 0x00646464UL));
    CALL(pixels[5] = GetPixel(mono_dc, 0, 0));
    DeleteDC(mono_dc);
    DeleteObject(mono);
    DeleteObject(red);

    return filled && set[0] == ODD && pixels[0] == RED && pixels[1] == CLR_INVALID &&
                   pixels[2] == BLACK && pixels[3] == WHITE && pixels[4] == ODD &&
                   set[1] == WHITE && set[2] == BLACK && pixels[5] == WHITE
               ? APP_GUI_BITMAPS_DRAW
               : 0;
}

/* The bitmap onto the window, doubled, inverted, and a mono one ANDed in the DC's colours. */
static unsigned long check_blit(void *dc, void *window_dc)
{
    static const unsigned char half[2] = {0x0F, 0x00};
    void *mono = CreateBitmap(8, 1, 1, 1, half);
    void *mono_dc = CreateCompatibleDC(screen);
    unsigned long pixels[6];
    int done[4];

    CALL(done[0] = BitBlt(window_dc, 0, 0, 10, 8, dc, 0, 0, SRCCOPY));
    CALL(pixels[0] = GetPixel(window_dc, 9, 7));
    CALL(pixels[1] = GetPixel(window_dc, 7, 6));
    CALL(done[1] = StretchBlt(window_dc, 20, 0, 20, 16, dc, 0, 0, 10, 8, SRCCOPY));
    CALL(pixels[2] = GetPixel(window_dc, 39, 15));
    CALL(pixels[3] = GetPixel(window_dc, 35, 13));
    CALL(done[2] = PatBlt(window_dc, 0, 0, 10, 8, DSTINVERT));
    CALL(pixels[4] = GetPixel(window_dc, 9, 7));

    /* 0 bits paint the destination's text colour, 1 bits its background colour. */
    SelectObject(mono_dc, mono);
    SetTextColor(window_dc, BLUE);
    SetBkColor(window_dc, WHITE);
    CALL(done[3] = BitBlt(window_dc, 50, 0, 8, 1, mono_dc, 0, 0, SRCAND));
    CALL(pixels[5] = GetPixel(window_dc, 50, 0));
    unsigned long kept = GetPixel(window_dc, 57, 0);

    DeleteDC(mono_dc);
    DeleteObject(mono);

    return done[0] && done[1] && done[2] && done[3] && pixels[0] == RED && pixels[1] == ODD &&
                   pixels[2] == RED && pixels[3] == ODD && pixels[4] == 0x00FFFF00UL &&
                   pixels[5] == BLUE && kept == WHITE
               ? APP_GUI_BITMAPS_BLIT
               : 0;
}

/* A DIB section's bits are the program's: written directly, read by GDI, and the other way. */
static unsigned long check_section(void)
{
    DIBSECTION section;
    RECT top_row = {0, 0, 4, 1};
    unsigned char *bits = 0;
    unsigned char *indexed = 0;
    void *dc = CreateCompatibleDC(screen);
    void *blue = CreateSolidBrush(BLUE);
    void *made;
    void *made8;
    unsigned long entry = 0x00563412UL;
    unsigned long pixels[3];
    int got;
    unsigned int set;

    header(4, 2, 24);
    CALL(made = CreateDIBSection(screen, &info, DIB_RGB_COLORS, (void **) &bits, 0, 0));
    CALL(got = GetObjectA(made, sizeof(section), &section));
    if (made == 0 || bits == 0) {
        DeleteDC(dc);
        return 0;
    }

    /* The first bytes are the bottom row's first pixel, blue green red. */
    bits[0] = 0x11;
    bits[1] = 0x22;
    bits[2] = 0x33;
    GdiFlush();
    SelectObject(dc, made);
    CALL(pixels[0] = GetPixel(dc, 0, 1));
    FillRect(dc, &top_row, blue);

    int written = bits[12] == 0xFF && bits[13] == 0 && bits[14] == 0 && bits[0] == 0x11;

    /* Two colours; the second replaced, the pixel follows at once. */
    header(8, 1, 8);
    info.header.biClrUsed = 2;
    info.colors[0] = 0x000000FFUL;
    info.colors[1] = 0x0000FF00UL;
    CALL(made8 = CreateDIBSection(screen, &info, DIB_RGB_COLORS, (void **) &indexed, 0, 0));
    SelectObject(dc, made8);
    if (indexed != 0) {
        indexed[0] = 1;
    }
    CALL(pixels[1] = GetPixel(dc, 0, 0));
    CALL(set = SetDIBColorTable(dc, 1, 1, &entry));
    CALL(pixels[2] = GetPixel(dc, 0, 0));
    SelectObject(dc, made);
    DeleteObject(made8);
    DeleteObject(blue);
    DeleteDC(dc);

    /* made is left behind, for the end of the process to give back. */
    return got == 84 && section.dsBm.bmBits == bits && section.dsBmih.biSizeImage == 24 &&
                   section.dsBm.bmWidthBytes == 12 && pixels[0] == 0x00112233UL && written &&
                   pixels[1] == 0x0000FF00UL && set == 1 && pixels[2] == 0x00123456UL
               ? APP_GUI_BITMAPS_SECTION
               : 0;
}

/* A bitmap read as a DIB, written from one, and DIBs drawn on the window. */
static unsigned long check_dibs(void *window_dc)
{
    static unsigned char out[8 * 32];
    static unsigned char small[2 * 8];
    int lines[6];
    unsigned long pixels[2];

    header(10, 8, 24);
    CALL(lines[0] = GetDIBits(screen, colour_bitmap, 0, 8, out, &info, DIB_RGB_COLORS));
    /* Bottom-up: the first row is the bitmap's last, whose last pixel is red. */
    int bottom_right_red = out[27] == 0 && out[28] == 0 && out[29] == 0xFF;

    header(0, 0, 0);
    CALL(lines[1] = GetDIBits(screen, colour_bitmap, 0, 0, 0, &info, DIB_RGB_COLORS));
    int described = info.header.biWidth == 10 && info.header.biHeight == 8 &&
                    info.header.biBitCount == 32 && info.header.biSizeImage == 320;

    header(10, 8, 24);
    out[0] = 0xFF;
    out[1] = 0;
    out[2] = 0;
    CALL(lines[2] = SetDIBits(screen, colour_bitmap, 0, 1, out, &info, DIB_RGB_COLORS));
    header(4, 8, 24);
    CALL(lines[3] = SetDIBits(screen, colour_bitmap, 0, 1, out, &info, DIB_RGB_COLORS));

    /* A 2x2 DIB: bottom row blue and green, top row red and white. */
    small[0] = 0xFF;
    small[3] = 0;
    small[4] = 0xFF;
    small[5] = 0;
    small[8] = 0;
    small[9] = 0;
    small[10] = 0xFF;
    small[11] = 0xFF;
    small[12] = 0xFF;
    small[13] = 0xFF;
    header(2, 2, 24);
    CALL(lines[4] = SetDIBitsToDevice(window_dc, 60, 0, 2, 2, 0, 0, 0, 2, small, &info,
                                      DIB_RGB_COLORS));
    CALL(pixels[0] = GetPixel(window_dc, 60, 1));
    CALL(lines[5] = StretchDIBits(window_dc, 70, 0, 4, 4, 0, 0, 2, 2, small, &info,
                                  DIB_RGB_COLORS, SRCCOPY));
    CALL(pixels[1] = GetPixel(window_dc, 73, 0));

    return lines[0] == 8 && bottom_right_red && lines[1] == 8 && described && lines[2] == 1 &&
                   lines[3] == 0 && lines[4] == 2 && pixels[0] == BLUE && lines[5] == 2 &&
                   pixels[1] == WHITE
               ? APP_GUI_BITMAPS_DIBS
               : 0;
}

/*
 * A DIB with the 12-byte OS/2 header, three-byte colour entries and one bit a
 * pixel, as most of CARDS.DLL's cards are: bottom up, so its first row of
 * bits is the picture's bottom row (yellow then blue), the second its top
 * (blue then yellow).
 */
static unsigned long check_core(void *window_dc)
{
    static const unsigned char core[] = {
        12, 0, 0, 0, 2, 0, 2, 0, 1, 0, 1, 0, /* bcSize, bcWidth, bcHeight, planes, bits */
        0xFF, 0, 0,                           /* entry 0, blue: B, G, R */
        0, 0xFF, 0xFF,                        /* entry 1, yellow */
    };
    static const unsigned char rows[8] = {0x80, 0, 0, 0, 0x40, 0, 0, 0};
    unsigned long pixels[4];
    int lines;

    CALL(lines = SetDIBitsToDevice(window_dc, 80, 0, 2, 2, 0, 0, 0, 2, rows,
                                   (const BITMAPINFO *) core, DIB_RGB_COLORS));
    CALL(pixels[0] = GetPixel(window_dc, 80, 1));
    CALL(pixels[1] = GetPixel(window_dc, 81, 1));
    CALL(pixels[2] = GetPixel(window_dc, 80, 0));
    CALL(pixels[3] = GetPixel(window_dc, 81, 0));

    return lines == 2 && pixels[0] == YELLOW && pixels[1] == BLUE && pixels[2] == BLUE &&
                   pixels[3] == YELLOW
               ? APP_GUI_BITMAPS_CORE
               : 0;
}

#define PICTURE_CX 24
#define PICTURE_CY 10
#define FIELD_CX 60
#define FIELD_CY 34

/* A bitmap of the screen's depth in a DC of its own, to draw in and compare. */
typedef struct
{
    void *dc;
    void *bitmap;
    unsigned long pixels[FIELD_CX * FIELD_CY];
} Field;

static Field whole;
static Field drawn;
static Field expected;
static unsigned char picture[PICTURE_CX * PICTURE_CY * 3];

static void field_open(Field *field, int width, int height)
{
    field->dc = CreateCompatibleDC(screen);
    field->bitmap = CreateCompatibleBitmap(screen, width, height);
    SelectObject(field->dc, field->bitmap);
}

static void field_close(Field *field)
{
    DeleteDC(field->dc);
    DeleteObject(field->bitmap);
}

static void fields_clear(void)
{
    PatBlt(drawn.dc, 0, 0, FIELD_CX, FIELD_CY, WHITENESS);
    PatBlt(expected.dc, 0, 0, FIELD_CX, FIELD_CY, WHITENESS);
}

static int fields_same(void)
{
    GetBitmapBits(drawn.bitmap, sizeof(drawn.pixels), drawn.pixels);
    GetBitmapBits(expected.bitmap, sizeof(expected.pixels), expected.pixels);

    return app_bytes_equal(drawn.pixels, expected.pixels, sizeof(drawn.pixels));
}

/* The picture's part with its top left corner at @p x and @p y, drawn as it is and stretched. */
static int part_as_of_whole(int x, int y, int width, int height)
{
    int down = info.header.biHeight < 0;
    int from = down ? y : PICTURE_CY - y - height;
    int lines;
    int same;

    fields_clear();
    CALL(lines = SetDIBitsToDevice(drawn.dc, 3, 2, (unsigned long) width, (unsigned long) height, x,
                                   from, 0, PICTURE_CY, picture, &info, DIB_RGB_COLORS));
    BitBlt(expected.dc, 3, 2, width, height, whole.dc, x, y, SRCCOPY);
    same = lines == PICTURE_CY && fields_same();

    /* Twice as wide and three times as high, mirrored; then shrunk to a half. */
    fields_clear();
    CALL(lines = StretchDIBits(drawn.dc, 55, 1, -2 * width, 3 * height, x, from, width, height,
                               picture, &info, DIB_RGB_COLORS, SRCCOPY));
    StretchBlt(expected.dc, 55, 1, -2 * width, 3 * height, whole.dc, x, y, width, height, SRCCOPY);
    same = same && lines == height && fields_same();

    fields_clear();
    StretchDIBits(drawn.dc, 1, 1, width / 2, height / 2, x, from, width, height, picture, &info,
                  DIB_RGB_COLORS, SRCCOPY);
    StretchBlt(expected.dc, 1, 1, width / 2, height / 2, whole.dc, x, y, width, height, SRCCOPY);

    return same && fields_same();
}

/* Scans @p first .. @p first + @p count - 1 handed over alone: only their rows are drawn. */
static int band_as_of_whole(int first, int count)
{
    int down = info.header.biHeight < 0;
    int top = down ? first : PICTURE_CY - first - count;
    int stride = PICTURE_CX * info.header.biBitCount / 8;
    int lines;

    fields_clear();
    CALL(lines = SetDIBitsToDevice(drawn.dc, 3, 2, PICTURE_CX, PICTURE_CY, 0, 0,
                                   (unsigned int) first, (unsigned int) count,
                                   picture + first * stride, &info, DIB_RGB_COLORS));
    BitBlt(expected.dc, 3, 2 + top, PICTURE_CX, count, whole.dc, 0, top, SRCCOPY);

    return lines == count && fields_same();
}

/* Bits that cannot be read are black, not what the memory taken for them held: here, white. */
static int unreadable_is_black(void)
{
    Field *left = &expected;

    field_open(left, PICTURE_CX, PICTURE_CY);
    PatBlt(left->dc, 0, 0, PICTURE_CX, PICTURE_CY, WHITENESS);
    field_close(left);

    field_open(&expected, FIELD_CX, FIELD_CY);
    fields_clear();
    CALL(StretchDIBits(drawn.dc, 2, 2, PICTURE_CX, PICTURE_CY, 0, 0, PICTURE_CX, PICTURE_CY,
                       (const void *) 0x10, &info, DIB_RGB_COLORS, SRCCOPY));
    PatBlt(expected.dc, 2, 2, PICTURE_CX, PICTURE_CY, BLACKNESS);

    return fields_same();
}

/*
 * A part of a DIB is what the same part of the whole is: from inside it,
 * from partly off it on every side, and from past it, which draws nothing;
 * in bands of scans; bottom up and top down, of 8 bits and of 24. An
 * operation that reads no source needs none of it.
 */
static unsigned long check_dib_parts(void)
{
    static const struct
    {
        int x;
        int y;
        int width;
        int height;
    } parts[] = {{0, 0, PICTURE_CX, PICTURE_CY}, {5, 3, 8, 4}, {-4, -2, 12, 6}, {18, 7, 12, 8},
                 {30, 2, 4, 4}};
    int right = 1;

    field_open(&whole, PICTURE_CX, PICTURE_CY);
    field_open(&drawn, FIELD_CX, FIELD_CY);
    field_open(&expected, FIELD_CX, FIELD_CY);
    for (unsigned long index = 0; index < sizeof(picture); index++) {
        picture[index] = (unsigned char) (index * 29UL + index / 7UL);
    }
    for (int kind = 0; kind < 4; kind++) {
        header(PICTURE_CX, kind % 2 == 0 ? PICTURE_CY : -PICTURE_CY,
               (unsigned short) (kind < 2 ? 8 : 24));
        for (unsigned long index = 0; kind < 2 && index < 256; index++) {
            info.colors[index] = index * 0x00050B03UL;
        }
        SetDIBitsToDevice(whole.dc, 0, 0, PICTURE_CX, PICTURE_CY, 0, 0, 0, PICTURE_CY, picture,
                          &info, DIB_RGB_COLORS);
        for (unsigned long index = 0; index < sizeof(parts) / sizeof(parts[0]); index++) {
            right = part_as_of_whole(parts[index].x, parts[index].y, parts[index].width,
                                     parts[index].height) &&
                    right;
        }
        right = band_as_of_whole(0, 4) && band_as_of_whole(4, 3) && band_as_of_whole(7, 3) && right;
    }

    fields_clear();
    CALL(StretchDIBits(drawn.dc, 2, 2, 8, 8, 100, 100, 2, 2, picture, &info, DIB_RGB_COLORS,
                       BLACKNESS));
    PatBlt(expected.dc, 2, 2, 8, 8, BLACKNESS);
    right = fields_same() && GetPixel(drawn.dc, 9, 9) == BLACK && right;
    field_close(&expected);
    right = unreadable_is_black() && right;

    field_close(&whole);
    field_close(&drawn);
    field_close(&expected);

    return right ? APP_GUI_BITMAPS_DIB_PARTS : 0;
}

/* Every pixel of the three a colour of its own, the same in each. */
static void fields_fill(void)
{
    for (unsigned long index = 0; index < FIELD_CX * FIELD_CY; index++) {
        whole.pixels[index] = (index * 0x00010307UL) & 0x00FFFFFFUL;
    }
    SetBitmapBits(whole.bitmap, sizeof(whole.pixels), whole.pixels);
    SetBitmapBits(drawn.bitmap, sizeof(whole.pixels), whole.pixels);
    SetBitmapBits(expected.bitmap, sizeof(whole.pixels), whole.pixels);
}

/*
 * A drawing that reads the bitmap it writes leaves what one from a copy of
 * the bitmap does: enlarged, mirrored and shrunk over itself, read from
 * partly off it, and copied in the pieces that a clip leaves.
 */
static int from_itself(void)
{
    static const int stretches[][8] = {
        {5, 4, 40, 20, 10, 6, 20, 15},  {30, 24, -25, -18, 8, 3, 25, 18},
        {2, 2, 30, 30, -6, -4, 24, 20}, {20, 10, 36, 20, 45, 22, 30, 20},
        {10, 8, 20, 10, 5, 5, 40, 25},
    };
    static const int copies[][4] = {{6, 3, 0, 0}, {0, 0, 7, 2}, {9, 5, -4, -3}, {2, 1, 30, 20}};
    int right = 1;

    for (unsigned long index = 0; index < sizeof(stretches) / sizeof(stretches[0]); index++) {
        const int *at = stretches[index];

        fields_fill();
        StretchBlt(drawn.dc, at[0], at[1], at[2], at[3], drawn.dc, at[4], at[5], at[6], at[7],
                   SRCCOPY);
        StretchBlt(expected.dc, at[0], at[1], at[2], at[3], whole.dc, at[4], at[5], at[6], at[7],
                   SRCCOPY);
        right = fields_same() && right;
    }
    ExcludeClipRect(drawn.dc, 20, 10, 30, 20);
    ExcludeClipRect(expected.dc, 20, 10, 30, 20);
    for (unsigned long index = 0; index < sizeof(copies) / sizeof(copies[0]); index++) {
        const int *at = copies[index];

        fields_fill();
        BitBlt(drawn.dc, at[0], at[1], 45, 25, drawn.dc, at[2], at[3], SRCCOPY);
        BitBlt(expected.dc, at[0], at[1], 45, 25, whole.dc, at[2], at[3], SRCCOPY);
        right = fields_same() && right;
    }

    return right;
}

/* Bits for two rows and a part of the third: the pixels past them stay as they were. */
static int part_of_bits(void)
{
    const unsigned long given = FIELD_CX * 2 + 7;
    int right = 1;

    fields_fill();
    for (unsigned long index = 0; index < FIELD_CX * FIELD_CY; index++) {
        whole.pixels[index] ^= 0x00FFFFFFUL;
    }
    SetBitmapBits(drawn.bitmap, given * sizeof(whole.pixels[0]), whole.pixels);
    fields_same();
    for (unsigned long index = 0; index < FIELD_CX * FIELD_CY; index++) {
        right = right && drawn.pixels[index] ==
                             (index < given ? whole.pixels[index] : expected.pixels[index]);
    }

    return right;
}

/* A check box keeps its size around the middle of a rectangle smaller than it. */
static int small_box(void)
{
    RECT small = {30, 16, 34, 20};
    RECT large = {26, 12, 38, 24};
    unsigned long corner;

    fields_clear();
    DrawFrameControl(drawn.dc, &small, DFC_BUTTON, DFCS_BUTTONCHECK);
    DrawFrameControl(expected.dc, &large, DFC_BUTTON, DFCS_BUTTONCHECK);
    corner = GetPixel(drawn.dc, 26, 12);

    return fields_same() && corner != WHITE && corner != CLR_INVALID;
}

static unsigned long check_fields(void)
{
    unsigned long bits;

    field_open(&whole, FIELD_CX, FIELD_CY);
    field_open(&drawn, FIELD_CX, FIELD_CY);
    field_open(&expected, FIELD_CX, FIELD_CY);

    bits = small_box() ? APP_GUI_BITMAPS_SMALL_BOX : 0;
    bits |= part_of_bits() ? APP_GUI_BITMAPS_PART_OF_BITS : 0;
    /* Last: it leaves a clip in both DCs. */
    bits |= from_itself() ? APP_GUI_BITMAPS_FROM_ITSELF : 0;

    field_close(&whole);
    field_close(&drawn);
    field_close(&expected);

    return bits;
}

/*
 * One colour's place in the tables of 8 bits and of 4, asked for in turn: in
 * each it has its own.
 */
static unsigned long check_tables(void)
{
    static unsigned char out[10 * 8];
    unsigned char red8[4] = {RED_OF_8, RED_OF_8, RED_OF_8, RED_OF_8};
    unsigned char back[4] = {0, 0, 0, 0};
    void *indexed = CreateBitmap(4, 1, 1, 8, red8);
    int right;

    header(10, 8, 8);
    GetDIBits(screen, colour_bitmap, 0, 1, out, &info, DIB_RGB_COLORS);
    right = out[9] == RED_OF_8;
    header(10, 8, 4);
    GetDIBits(screen, colour_bitmap, 0, 1, out, &info, DIB_RGB_COLORS);
    right = right && (out[4] & 0x0FU) == RED_OF_4;
    GetBitmapBits(indexed, sizeof(back), back);
    right = right && back[0] == RED_OF_8 && back[3] == RED_OF_8;
    DeleteObject(indexed);

    return right ? APP_GUI_BITMAPS_TABLES : 0;
}

/*
 * A mono pattern in the DC's colours, a hatch over its background (HS_CROSS
 * crosses at row 4 and column 4, Q52BMP2 hatch), and the brush origin, which
 * a brush takes when it is realized: selected again it keeps the old one,
 * until UnrealizeObject.
 */
static unsigned long check_brushes(void *dc)
{
    static const unsigned short stripes[8] = {0x0F0F, 0x0F0F, 0x0F0F, 0x0F0F,
                                              0x0F0F, 0x0F0F, 0x0F0F, 0x0F0F};
    RECT square = {0, 0, 8, 8};
    POINT previous = {7, 7};
    POINT now = {7, 7};
    void *pattern_bits = CreateBitmap(8, 8, 1, 1, stripes);
    void *pattern;
    void *hatch;
    unsigned long pixels[7];
    int origin[3];

    SelectObject(dc, colour_bitmap);
    SetTextColor(dc, RED);
    SetBkColor(dc, BLUE);
    CALL(pattern = CreatePatternBrush(pattern_bits));
    DeleteObject(pattern_bits);
    FillRect(dc, &square, pattern);
    CALL(pixels[0] = GetPixel(dc, 0, 0));
    CALL(pixels[1] = GetPixel(dc, 7, 0));

    CALL(hatch = CreateHatchBrush(HS_CROSS, RED));
    SelectObject(dc, hatch);
    SetBkColor(dc, WHITE);
    PatBlt(dc, 0, 0, 8, 8, PATCOPY);
    CALL(pixels[2] = GetPixel(dc, 0, 4));
    CALL(pixels[3] = GetPixel(dc, 0, 0));

    CALL(origin[0] = SetBrushOrgEx(dc, 1, 2, &previous));
    CALL(origin[1] = GetBrushOrgEx(dc, &now));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    SelectObject(dc, hatch);
    PatBlt(dc, 0, 0, 8, 8, PATCOPY);
    CALL(pixels[4] = GetPixel(dc, 0, 4));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    CALL(origin[2] = UnrealizeObject(hatch));
    SelectObject(dc, hatch);
    PatBlt(dc, 0, 0, 8, 8, PATCOPY);
    CALL(pixels[5] = GetPixel(dc, 0, 6));
    CALL(pixels[6] = GetPixel(dc, 0, 4));
    SelectObject(dc, GetStockObject(WHITE_BRUSH));
    SetBrushOrgEx(dc, 0, 0, 0);
    SetTextColor(dc, BLACK);
    SetBkColor(dc, WHITE);
    DeleteObject(hatch);
    DeleteObject(pattern);

    return pattern != 0 && pixels[0] == RED && pixels[1] == BLUE && pixels[2] == RED &&
                   pixels[3] == WHITE && origin[0] && previous.x == 0 && previous.y == 0 &&
                   origin[1] && now.x == 1 && now.y == 2 && pixels[4] == RED && origin[2] &&
                   pixels[5] == RED && pixels[6] == WHITE
               ? APP_GUI_BITMAPS_BRUSHES
               : 0;
}

/* No palette on this screen: the static twenty, nothing realized, every colour its own. */
static unsigned long check_palette(void *dc)
{
    static unsigned char entries[256 * 4];
    void *halftone;
    void *previous;
    unsigned int count;
    unsigned int realized;
    unsigned long nearest;
    unsigned long type;

    CALL(halftone = CreateHalftonePalette(screen));
    CALL(count = GetPaletteEntries(halftone, 0, 256, entries));
    CALL(type = GetObjectType(halftone));
    CALL(previous = SelectPalette(dc, halftone, 0));
    CALL(realized = RealizePalette(dc));
    CALL(nearest = GetNearestColor(screen, 0x00030201UL));
    SelectPalette(dc, previous, 0);
    DeleteObject(halftone);

    return halftone != 0 && count == 20 && entries[32] == 192 && entries[33] == 220 &&
                   entries[34] == 192 && type == OBJ_PAL &&
                   previous == GetStockObject(DEFAULT_PALETTE) && realized == 0 &&
                   nearest == 0x00030201UL
               ? APP_GUI_BITMAPS_PALETTE
               : 0;
}

/* One DC at a time holds a bitmap; deleting it there keeps it, deleting it after does not. */
static unsigned long check_limits(void *dc)
{
    void *other = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 4, 4);
    void *second;
    int deleted[2];
    unsigned long types[2];

    SelectObject(dc, bitmap);
    CALL(second = SelectObject(other, bitmap));
    CALL(deleted[0] = DeleteObject(bitmap));
    CALL(types[0] = GetObjectType(bitmap));
    SelectObject(dc, colour_bitmap);
    CALL(deleted[1] = DeleteObject(bitmap));
    CALL(types[1] = GetObjectType(bitmap));
    DeleteDC(other);

    return bitmap != 0 && second == 0 && deleted[0] && types[0] == OBJ_BITMAP && deleted[1] &&
                   types[1] == 0
               ? APP_GUI_BITMAPS_LIMITS
               : 0;
}

/*
 * A source larger than any bitmap, begun inside one, draws nothing, however
 * near its far edge comes to the last number an int holds or goes past it: it
 * would be shrunk, and the mode a DC starts with reads all that it shrinks.
 */
static int past_every_bitmap(void)
{
    static const int sources[][4] = {
        {2, 0, 0x7FFFFFFF, 10},  {0, 2, 10, 0x7FFFFFFF},  {2, 2, 0x7FFFFFFF, 0x7FFFFFFF},
        {1, 0, 0x7FFFFFFF, 10},  {0, 0, 0x7FFFFFFF, 10},  {5, 5, 0x40000000, 0x7FFFFFFF - 1},
        {5, 0, -0x7FFFFFFF, 10}, {0, 5, 10, -0x7FFFFFFF}, {3, 0, FIELD_CX, 10},
    };
    int right = 1;

    field_open(&whole, FIELD_CX, FIELD_CY);
    field_open(&drawn, FIELD_CX, FIELD_CY);
    field_open(&expected, FIELD_CX, FIELD_CY);
    fields_clear();
    for (unsigned long index = 0; index < sizeof(sources) / sizeof(sources[0]); index++) {
        const int *from = sources[index];
        int done;

        CALL(done = StretchBlt(drawn.dc, 0, 0, 10, 10, whole.dc, from[0], from[1], from[2],
                               from[3], SRCCOPY));
        right = done && right;
    }
    right = fields_same() && right;
    field_close(&whole);
    field_close(&drawn);
    field_close(&expected);

    return right;
}

void mainCRTStartup(void)
{
    WNDCLASSA window_class;
    unsigned long bits = 0;
    void *window;

    window_class.style = 0;
    window_class.lpfnWndProc = (void *) DefWindowProcA;
    window_class.cbClsExtra = 0;
    window_class.cbWndExtra = 0;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hIcon = 0;
    window_class.hCursor = 0;
    window_class.hbrBackground = (void *) (COLOR_WINDOW + 1);
    window_class.lpszMenuName = 0;
    window_class.lpszClassName = "F95_BITMAPS";

    RegisterClassA(&window_class);
    window = CreateWindowExA(0, "F95_BITMAPS", "bitmaps", WS_OVERLAPPEDWINDOW, 40, 40, 320, 200,
                             0, 0, GetModuleHandleA(0), 0);
    screen = GetDC(0);

    if (window != 0 && screen != 0) {
        void *dc = CreateCompatibleDC(screen);
        void *window_dc;

        ShowWindow(window, SW_SHOW);
        window_dc = GetDC(window);
        bits |= check_memory_dc();
        bits |= check_create();
        bits |= check_draw(dc);
        bits |= check_blit(dc, window_dc);
        bits |= check_section();
        bits |= check_dibs(window_dc);
        bits |= check_core(window_dc);
        bits |= check_tables();
        bits |= check_dib_parts();
        bits |= check_fields();
        bits |= check_brushes(dc);
        bits |= check_palette(dc);
        bits |= past_every_bitmap() ? check_limits(dc) : 0;
        ReleaseDC(window, window_dc);
        /* dc and colour_bitmap stay, selected, for the end of the process to give back. */
    }
    if (stack_balanced) {
        bits |= APP_GUI_BITMAPS_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(bits));
}
