/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * GDI32's calls Paint and MFC import that GDI here lacked (ADR-250), each
 * drawn into a memory DC and read back pixel by pixel. The rules no probe
 * measured yet are PROVISIONAL, so these checks hold what the rules say, not
 * Windows 95's pixels; Q100GDI measures those. It reports through its
 * exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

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
    long bmType;
    long bmWidth;
    long bmHeight;
    long bmWidthBytes;
    unsigned short bmPlanes;
    unsigned short bmBitsPixel;
    void *bmBits;
} BITMAP;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) void *__stdcall CreateDIBitmap(void *hdc, const BITMAPINFOHEADER *lpbmih,
                                                    unsigned long fdwInit, const void *lpbInit,
                                                    const void *lpbmi, unsigned int fuUsage);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall StretchBlt(void *hdcDest, int nXOriginDest, int nYOriginDest,
                                               int nWidthDest, int nHeightDest, void *hdcSrc,
                                               int nXOriginSrc, int nYOriginSrc, int nWidthSrc,
                                               int nHeightSrc, unsigned long dwRop);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth, int nHeight,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, POINT *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);
__declspec(dllimport) int __stdcall Polyline(void *hdc, const POINT *lppt, int cPoints);
__declspec(dllimport) int __stdcall PolylineTo(void *hdc, const POINT *lppt, unsigned long cCount);
__declspec(dllimport) int __stdcall Polygon(void *hdc, const POINT *lpPoints, int nCount);
__declspec(dllimport) int __stdcall SetPolyFillMode(void *hdc, int iPolyFillMode);
__declspec(dllimport) int __stdcall GetPolyFillMode(void *hdc);
__declspec(dllimport) void *__stdcall CreatePolygonRgn(const POINT *lppt, int cPoints,
                                                      int fnPolyFillMode);
__declspec(dllimport) int __stdcall FillRgn(void *hdc, void *hrgn, void *hbr);
__declspec(dllimport) int __stdcall GetRgnBox(void *hrgn, RECT *lprc);
__declspec(dllimport) int __stdcall OffsetRgn(void *hrgn, int x, int y);
__declspec(dllimport) int __stdcall PtInRegion(void *hrgn, int x, int y);
__declspec(dllimport) void *__stdcall CreateRectRgn(int nLeftRect, int nTopRect, int nRightRect,
                                                   int nBottomRect);
__declspec(dllimport) int __stdcall SelectClipRgn(void *hdc, void *hrgn);
__declspec(dllimport) int __stdcall ExtSelectClipRgn(void *hdc, void *hrgn, int fnMode);
__declspec(dllimport) int __stdcall RoundRect(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                              int nBottomRect, int nWidth, int nHeight);
__declspec(dllimport) int __stdcall PolyBezier(void *hdc, const POINT *lppt, unsigned long cPoints);
__declspec(dllimport) int __stdcall PolyBezierTo(void *hdc, const POINT *lppt, unsigned long cCount);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect, int nRightRect,
                                              int nBottomRect);
__declspec(dllimport) int __stdcall ExtFloodFill(void *hdc, int nXStart, int nYStart,
                                                 unsigned long crColor, unsigned int fuFillType);

#define CBM_INIT 0x04UL
#define WHITENESS 0x00FF0062UL
#define SRCCOPY 0x00CC0020UL
#define BLACKNESS 0x00000042UL
#define RGN_AND 1
#define RGN_COPY 5
#define RGN_DIFF 4
#define BLACK_BRUSH 4
#define GRAY_BRUSH 2
#define FLOODFILLBORDER 0
#define FLOODFILLSURFACE 1
#define GRAY 0x808080UL
#define NULL_PEN 8
#define ALTERNATE 1
#define WINDING 2
#define NULLREGION 1
#define COMPLEXREGION 3
#define BLACK 0x000000UL
#define WHITE 0xFFFFFFUL
#define DIB_RGB_COLORS 0
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static void *screen;

/*
 * CreateDIBitmap: on the screen's DC a colour bitmap holding the DIB's rows,
 * the first of them the bottom one; in a fresh memory DC a monochrome one.
 */
static void check_dibitmap(void)
{
    static const BITMAPINFOHEADER header = {40, 2, 2, 1, 24, 0, 0, 0, 0, 0, 0};
    /* Two rows of two 24-bit pixels, each row padded to four bytes: blue first. */
    static const unsigned char bits[16] = {0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0, 0,
                                           0xFF, 0x00, 0x00, 0xFF, 0xFF, 0xFF, 0, 0};
    void *memory;
    void *fresh;
    void *colour;
    void *mono;
    BITMAP described;
    unsigned long top_left;
    unsigned long bottom_left;

    CALL(memory = CreateCompatibleDC(screen));
    CALL(colour = CreateDIBitmap(screen, &header, CBM_INIT, bits, &header, DIB_RGB_COLORS));
    SelectObject(memory, colour);
    CALL(top_left = GetPixel(memory, 0, 0));
    CALL(bottom_left = GetPixel(memory, 0, 1));
    if (colour != 0 && top_left == RGB(0, 0, 0xFF) && bottom_left == RGB(0xFF, 0, 0)) {
        checks |= APP_GUI_GDIP_DIBITMAP;
    }
    DeleteDC(memory);
    DeleteObject(colour);

    CALL(fresh = CreateCompatibleDC(screen));
    CALL(mono = CreateDIBitmap(fresh, &header, 0, 0, 0, DIB_RGB_COLORS));
    app_fill(&described, 0, sizeof(described));
    GetObjectA(mono, sizeof(described), &described);
    if (mono != 0 && described.bmBitsPixel == 1 && described.bmWidth == 2 &&
        described.bmHeight == 2) {
        checks |= APP_GUI_GDIP_DIBITMAP_MONO;
    }
    DeleteDC(fresh);
    DeleteObject(mono);
}

/* A white 40x40 canvas in a memory DC of its own, the stock black pen in it. */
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

/*
 * Polyline joins the points as LineTo would, the last left out, and moves
 * nothing; PolylineTo starts at the position and leaves it at its last
 * point. Two hundred points are drawn, past the old limit of 128.
 */
static void check_polyline(void)
{
    static const POINT corner[3] = {{2, 2}, {10, 2}, {10, 10}};
    static const POINT across[1] = {{8, 15}};
    static POINT zigzag[200];
    int drawn;
    int drawn_to;
    int drawn_many;

    canvas_open();
    MoveToEx(canvas, 30, 30, 0);
    CALL(drawn = Polyline(canvas, corner, 3));
    LineTo(canvas, 30, 35);
    if (drawn && black_at(2, 2) && black_at(9, 2) && black_at(10, 2) && black_at(10, 9) &&
        !black_at(10, 10) && black_at(30, 30) && black_at(30, 34)) {
        checks |= APP_GUI_GDIP_POLYLINE;
    }

    MoveToEx(canvas, 2, 15, 0);
    CALL(drawn_to = PolylineTo(canvas, across, 1));
    LineTo(canvas, 8, 18);
    if (drawn_to && black_at(2, 15) && black_at(7, 15) && black_at(8, 15) && black_at(8, 17) &&
        !black_at(1, 15)) {
        checks |= APP_GUI_GDIP_POLYLINE_TO;
    }

    for (int index = 0; index < 200; index++) {
        zigzag[index].x = 20 + (index % 2) * 10;
        zigzag[index].y = 20 + index / 20;
    }
    CALL(drawn_many = Polyline(canvas, zigzag, 200));
    if (drawn_many && black_at(25, 29)) {
        checks |= APP_GUI_GDIP_POLYLINE_MANY;
    }
    canvas_close();
}

/*
 * The fill mode is kept as given and answered back (Q66GDI fill); a star
 * filled by winding fills its middle, which alternately is left out.
 */
static void check_fill_mode(void)
{
    static const POINT star[5] = {{16, 2}, {8, 27}, {29, 12}, {3, 12}, {24, 27}};
    static const POINT box[4] = {{5, 30}, {15, 30}, {15, 36}, {5, 36}};
    int got0;
    int setw;
    int getw;
    int seta;
    int set3;
    int get3;
    int alternate_middle;
    int winding_middle;

    canvas_open();
    CALL(got0 = GetPolyFillMode(canvas));
    CALL(setw = SetPolyFillMode(canvas, WINDING));
    CALL(getw = GetPolyFillMode(canvas));
    CALL(seta = SetPolyFillMode(canvas, ALTERNATE));
    CALL(set3 = SetPolyFillMode(canvas, 3));
    CALL(get3 = GetPolyFillMode(canvas));
    if (got0 == 1 && setw == 1 && getw == 2 && seta == 2 && set3 == 1 && get3 == 3) {
        checks |= APP_GUI_GDIP_FILL_MODE;
    }

    SelectObject(canvas, GetStockObject(NULL_PEN));
    SelectObject(canvas, GetStockObject(BLACK_BRUSH));
    SetPolyFillMode(canvas, ALTERNATE);
    CALL(Polygon(canvas, star, 5));
    alternate_middle = black_at(16, 17);
    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
    SetPolyFillMode(canvas, WINDING);
    CALL(Polygon(canvas, star, 5));
    winding_middle = black_at(16, 17);
    /* Each run of a winding fill ends where an alternate one does: the last pixel before the edge. */
    CALL(Polygon(canvas, box, 4));
    if (!alternate_middle && winding_middle && black_at(16, 6) && black_at(5, 12) &&
        black_at(5, 33) && black_at(14, 33) && !black_at(15, 33)) {
        checks |= APP_GUI_GDIP_WINDING;
    }
    canvas_close();
}

/* Whether the region is of that type and answers that box. */
static int has_box(void *region, int type, long left, long top, long right, long bottom)
{
    RECT box = {-1, -1, -1, -1};
    int got;

    CALL(got = GetRgnBox(region, &box));

    return got == type && box.left == left && box.top == top && box.right == right &&
           box.bottom == bottom;
}

/*
 * A polygon's region answers its points' own box, though the star's first
 * pixels lie two rows below its tip, and keeps it when it is moved; a fill
 * mode of 0 is WINDING and 3 ALTERNATE; two points make an empty region and
 * one makes none (Q100GSHP, polygons).
 */
static int polygon_boxes_hold(void)
{
    static const POINT star[5] = {{16, 2}, {8, 27}, {29, 12}, {3, 12}, {24, 27}};
    void *winding;
    void *alternate;
    void *line;
    void *dot;
    int held;

    CALL(winding = CreatePolygonRgn(star, 5, 0));
    CALL(alternate = CreatePolygonRgn(star, 5, 3));
    CALL(line = CreatePolygonRgn(star, 2, ALTERNATE));
    CALL(dot = CreatePolygonRgn(star, 1, ALTERNATE));
    held = has_box(winding, COMPLEXREGION, 3, 2, 29, 27) && !PtInRegion(winding, 16, 2) &&
           PtInRegion(winding, 16, 4) && PtInRegion(winding, 16, 17) &&
           !PtInRegion(alternate, 16, 17) && has_box(line, NULLREGION, 0, 0, 0, 0) && dot == 0 &&
           OffsetRgn(winding, 10, 20) == COMPLEXREGION &&
           has_box(winding, COMPLEXREGION, 13, 22, 39, 47);
    DeleteObject(winding);
    DeleteObject(alternate);
    DeleteObject(line);

    return held;
}

/*
 * A polygon's region holds the pixels its fill would, FillRgn brushes
 * them; ExtSelectClipRgn cuts the clip by a region, and RGN_COPY with none
 * takes the clip away.
 */
static void check_regions(void)
{
    static const POINT triangle[3] = {{2, 2}, {14, 2}, {2, 14}};
    void *polygon;
    void *left;
    void *right;
    int filled;
    int cut;
    int freed;

    canvas_open();
    CALL(polygon = CreatePolygonRgn(triangle, 3, ALTERNATE));
    CALL(filled = FillRgn(canvas, polygon, GetStockObject(BLACK_BRUSH)));
    if (polygon != 0 && filled && black_at(2, 2) && black_at(3, 3) && black_at(7, 7) &&
        !black_at(12, 12) && !black_at(20, 20) && polygon_boxes_hold()) {
        checks |= APP_GUI_GDIP_POLYGON_REGION;
    }
    DeleteObject(polygon);

    PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
    left = CreateRectRgn(0, 0, 20, 20);
    right = CreateRectRgn(10, 0, 40, 40);
    SelectClipRgn(canvas, left);
    CALL(cut = ExtSelectClipRgn(canvas, right, RGN_AND));
    PatBlt(canvas, 0, 0, 40, 40, BLACKNESS);
    if (cut != 0 && black_at(15, 5) && !black_at(5, 5) && !black_at(25, 5) && !black_at(15, 25)) {
        CALL(freed = ExtSelectClipRgn(canvas, 0, RGN_COPY));
        PatBlt(canvas, 0, 0, 40, 40, BLACKNESS);
        if (freed != 0 && black_at(5, 5) && black_at(25, 25)) {
            /* The clip less a region: what is outside it is drawn, what is inside is not. */
            PatBlt(canvas, 0, 0, 40, 40, WHITENESS);
            CALL(cut = ExtSelectClipRgn(canvas, left, RGN_DIFF));
            PatBlt(canvas, 0, 0, 40, 40, BLACKNESS);
            if (cut != 0 && !black_at(5, 5) && black_at(25, 25) && black_at(5, 25)) {
                checks |= APP_GUI_GDIP_EXT_CLIP;
            }
            ExtSelectClipRgn(canvas, 0, RGN_COPY);
        }
    }
    DeleteObject(left);
    DeleteObject(right);
    canvas_close();
}

/* A rectangle with its corners an ellipse's quarters: the edges drawn, the corners not. */
static void check_round_rect(void)
{
    int drawn;

    canvas_open();
    CALL(drawn = RoundRect(canvas, 2, 2, 23, 23, 8, 8));
    if (drawn && !black_at(2, 2) && !black_at(22, 22) && black_at(12, 2) && black_at(2, 12) &&
        black_at(22, 12) && black_at(12, 22) && !black_at(12, 12)) {
        checks |= APP_GUI_GDIP_ROUND_RECT;
    }
    canvas_close();
}

/* Run 12's arch (Q100GDI b_arch) as Windows 95 drew it: its 72 pixels, row by row. */
static const POINT arch_pixels[] = {
    {30, 13}, {31, 13}, {32, 13}, {33, 13}, {34, 13}, {26, 14}, {27, 14}, {28, 14}, {29, 14},
    {35, 14}, {36, 14}, {37, 14}, {38, 14}, {24, 15}, {25, 15}, {39, 15}, {40, 15}, {22, 16},
    {23, 16}, {41, 16}, {42, 16}, {20, 17}, {21, 17}, {43, 17}, {44, 17}, {19, 18}, {45, 18},
    {17, 19}, {18, 19}, {46, 19}, {47, 19}, {16, 20}, {48, 20}, {15, 21}, {49, 21}, {14, 22},
    {50, 22}, {13, 23}, {51, 23}, {13, 24}, {51, 24}, {12, 25}, {52, 25}, {11, 26}, {53, 26},
    {10, 27}, {54, 27}, {9, 28},  {55, 28}, {9, 29},  {55, 29}, {8, 30},  {56, 30}, {8, 31},
    {56, 31}, {7, 32},  {57, 32}, {7, 33},  {57, 33}, {7, 34},  {57, 34}, {6, 35},  {58, 35},
    {6, 36},  {58, 36}, {5, 37},  {59, 37}, {5, 38},  {59, 38}, {4, 39},  {60, 39}, {4, 40},
};

#define ARCH_WIDTH 64
#define ARCH_HEIGHT 48

/* Whether the arch drawn into a canvas of its own lights its 72 pixels and no other. */
static int arch_as_measured(void)
{
    static const POINT arch[4] = {{4, 40}, {16, 4}, {48, 4}, {60, 40}};
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, ARCH_WIDTH, ARCH_HEIGHT);
    unsigned int lit = 0;
    int right = dc != 0 && bitmap != 0;

    SelectObject(dc, bitmap);
    PatBlt(dc, 0, 0, ARCH_WIDTH, ARCH_HEIGHT, WHITENESS);
    right = right && PolyBezier(dc, arch, 4);
    for (int y = 0; y < ARCH_HEIGHT; y++) {
        for (int x = 0; x < ARCH_WIDTH; x++) {
            lit += GetPixel(dc, x, y) == BLACK ? 1U : 0U;
        }
    }
    for (unsigned int index = 0; index < sizeof(arch_pixels) / sizeof(arch_pixels[0]); index++) {
        right = right && GetPixel(dc, arch_pixels[index].x, arch_pixels[index].y) == BLACK;
    }
    DeleteDC(dc);
    DeleteObject(bitmap);

    return right && lit == sizeof(arch_pixels) / sizeof(arch_pixels[0]);
}

/*
 * A curve flattened as Windows 95 flattens one (run 12's arch, every pixel);
 * a count that is not three curves' and one is refused.
 */
static void check_bezier(void)
{
    static const POINT bad[5] = {{0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}};
    static const POINT onward[3] = {{10, 36}, {20, 36}, {30, 30}};
    int refused;
    int drawn_to;

    canvas_open();
    CALL(refused = PolyBezier(canvas, bad, 5));
    if (!refused && arch_as_measured()) {
        checks |= APP_GUI_GDIP_BEZIER;
    }

    MoveToEx(canvas, 2, 36, 0);
    CALL(drawn_to = PolyBezierTo(canvas, onward, 3));
    LineTo(canvas, 30, 38);
    if (drawn_to && black_at(2, 36) && black_at(30, 31) && black_at(30, 37)) {
        checks |= APP_GUI_GDIP_BEZIER_TO;
    }
    canvas_close();
}

/* A bitmap painted black and given back: what memory taken after it holds. */
static void leave_black_behind(void)
{
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, 40, 40);
    void *before = SelectObject(dc, bitmap);

    PatBlt(dc, 0, 0, 40, 40, BLACKNESS);
    SelectObject(dc, before);
    DeleteObject(bitmap);
    DeleteDC(dc);
}

/*
 * A DC drawn onto itself: the source is read whole before anything is
 * written. Mirrored left to right, as Paint flips its picture, a mark near
 * the left edge ends near the right, and the left is left white. From partly
 * off the bitmap, copied in the pieces of a clip region or stretched, the
 * mark moves once, and the pixels with no source stay as they were.
 */
static void check_in_place(void)
{
    void *hole = CreateRectRgn(30, 30, 32, 32);
    int mirrored;
    int copied;
    int stretched;
    int right;

    canvas_open();
    PatBlt(canvas, 2, 5, 3, 4, BLACKNESS);
    CALL(mirrored = StretchBlt(canvas, 0, 0, 40, 40, canvas, 39, 0, -40, 40, SRCCOPY));
    right = mirrored && black_at(37, 5) && black_at(35, 8) && GetPixel(canvas, 2, 5) == WHITE &&
            GetPixel(canvas, 34, 5) == WHITE && GetPixel(canvas, 37, 9) == WHITE;
    canvas_close();

    leave_black_behind();
    canvas_open();
    PatBlt(canvas, 2, 5, 3, 4, BLACKNESS);
    ExtSelectClipRgn(canvas, hole, RGN_DIFF);
    CALL(copied = BitBlt(canvas, 0, 0, 20, 20, canvas, -8, 0, SRCCOPY));
    right = right && copied && black_at(10, 5) && black_at(12, 8) && black_at(2, 5) &&
            GetPixel(canvas, 0, 0) == WHITE && GetPixel(canvas, 7, 19) == WHITE &&
            GetPixel(canvas, 13, 5) == WHITE;
    canvas_close();

    canvas_open();
    PatBlt(canvas, 2, 5, 3, 4, BLACKNESS);
    CALL(stretched = StretchBlt(canvas, 0, 0, 40, 40, canvas, -4, 0, 40, 40, SRCCOPY));
    right = right && stretched && black_at(6, 5) && black_at(8, 8) && black_at(2, 5) &&
            GetPixel(canvas, 0, 0) == WHITE && GetPixel(canvas, 10, 5) == WHITE;
    canvas_close();

    DeleteObject(hole);
    if (right) {
        checks |= APP_GUI_GDIP_IN_PLACE;
    }
}

/*
 * FLOODFILLSURFACE fills the start's colour as far as it reaches, four ways;
 * FLOODFILLBORDER fills out to the colour; a start that cannot be filled is
 * FALSE.
 */
static void check_flood(void)
{
    int inside;
    int refused;
    int outside;

    canvas_open();
    Rectangle(canvas, 5, 5, 20, 20);
    SelectObject(canvas, GetStockObject(BLACK_BRUSH));
    CALL(inside = ExtFloodFill(canvas, 10, 10, WHITE, FLOODFILLSURFACE));
    CALL(refused = ExtFloodFill(canvas, 5, 5, WHITE, FLOODFILLSURFACE));
    if (inside && !refused && black_at(10, 10) && black_at(6, 6) && black_at(18, 18) &&
        !black_at(2, 2) && !black_at(25, 10)) {
        checks |= APP_GUI_GDIP_FLOOD_SURFACE;
    }
    canvas_close();

    canvas_open();
    Rectangle(canvas, 5, 5, 20, 20);
    SelectObject(canvas, GetStockObject(GRAY_BRUSH));
    CALL(outside = ExtFloodFill(canvas, 2, 2, BLACK, FLOODFILLBORDER));
    if (outside && GetPixel(canvas, 2, 2) == GRAY && GetPixel(canvas, 39, 39) == GRAY &&
        GetPixel(canvas, 10, 10) == WHITE && black_at(5, 5)) {
        checks |= APP_GUI_GDIP_FLOOD_BORDER;
    }
    canvas_close();
}

void mainCRTStartup(void)
{
    CALL(screen = GetDC(0));

    check_in_place();
    check_flood();

    check_bezier();

    check_round_rect();

    check_regions();

    check_dibitmap();
    check_polyline();
    check_fill_mode();

    ReleaseDC(0, screen);
    if (stack_balanced) {
        checks |= APP_GUI_GDIP_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
