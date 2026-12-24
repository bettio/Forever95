/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * A pen and a brush made with PALETTEINDEX have no colour of their own: each
 * time they draw, it is that entry of the palette the DC holds then (Q100PAL
 * pindex, which w95t.q100pal holds). The same tools draw here by every way they
 * have to the screen, with no palette selected and with two in turn, and fill
 * the controls whose parent answers with such a brush. The program reports
 * through its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    unsigned char palPalEntry[4][4];
} LOGPALETTE4;

typedef struct
{
    unsigned int lbStyle;
    unsigned long lbColor;
    long lbHatch;
} LOGBRUSH;

typedef struct
{
    unsigned int lopnStyle;
    long lopnWidth[2];
    unsigned long lopnColor;
} LOGPEN;

typedef struct
{
    long left;
    long top;
    long right;
    long bottom;
} RECT;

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

__declspec(dllimport) void *__stdcall GetModuleHandleA(const char *lpModuleName);
__declspec(dllimport) unsigned short __stdcall RegisterClassA(const WNDCLASSA *lpWndClass);
__declspec(dllimport) void *__stdcall CreateWindowExA(unsigned long dwExStyle,
                                                      const char *lpClassName,
                                                      const char *lpWindowName,
                                                      unsigned long dwStyle, int X, int Y,
                                                      int nWidth, int nHeight, void *hWndParent,
                                                      void *hMenu, void *hInstance, void *lpParam);
__declspec(dllimport) int __stdcall DestroyWindow(void *hWnd);
__declspec(dllimport) int __stdcall UpdateWindow(void *hWnd);
__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) int __stdcall GetClientRect(void *hWnd, RECT *lpRect);
__declspec(dllimport) long __stdcall DefWindowProcA(void *hWnd, unsigned int Msg,
                                                    unsigned int wParam, long lParam);
__declspec(dllimport) int __stdcall FillRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) int __stdcall FrameRect(void *hDC, const RECT *lprc, void *hbr);
__declspec(dllimport) void *__stdcall CreatePalette(const LOGPALETTE4 *plpal);
__declspec(dllimport) void *__stdcall SelectPalette(void *hdc, void *hpal, int bForceBackground);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) int __stdcall GetObjectA(void *hgdiobj, int cbBuffer, void *lpvObject);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall CreateBitmap(int nWidth, int nHeight, unsigned int cPlanes,
                                                   unsigned int cBitsPerPel, const void *lpvBits);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);
__declspec(dllimport) unsigned long __stdcall SetBkColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetBkColor(void *hdc);
__declspec(dllimport) void *__stdcall CreatePen(int fnPenStyle, int nWidth, unsigned long crColor);
__declspec(dllimport) void *__stdcall ExtCreatePen(unsigned long dwPenStyle, unsigned long dwWidth,
                                                   const LOGBRUSH *lplb, unsigned long dwStyleCount,
                                                   const unsigned long *lpStyle);
__declspec(dllimport) void *__stdcall CreateSolidBrush(unsigned long crColor);
__declspec(dllimport) void *__stdcall CreateBrushIndirect(const LOGBRUSH *lplb);
__declspec(dllimport) void *__stdcall CreateHatchBrush(int fnStyle, unsigned long clrref);
__declspec(dllimport) int __stdcall PatBlt(void *hdc, int nXLeft, int nYLeft, int nWidth,
                                           int nHeight, unsigned long dwRop);
__declspec(dllimport) int __stdcall BitBlt(void *hdcDest, int nXDest, int nYDest, int nWidth,
                                           int nHeight, void *hdcSrc, int nXSrc, int nYSrc,
                                           unsigned long dwRop);
__declspec(dllimport) int __stdcall Rectangle(void *hdc, int nLeftRect, int nTopRect,
                                              int nRightRect, int nBottomRect);
__declspec(dllimport) int __stdcall MoveToEx(void *hdc, int X, int Y, void *lpPoint);
__declspec(dllimport) int __stdcall LineTo(void *hdc, int nXEnd, int nYEnd);

#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define PALETTEINDEX(i) (0x01000000UL | (unsigned long) (i))
#define DEFAULT_PALETTE 15
#define PATCOPY 0x00F00021UL
#define SRCCOPY 0x00CC0020UL
#define WHITENESS 0x00FF0062UL
#define WHITE RGB(0xFF, 0xFF, 0xFF)
#define PS_SOLID 0
#define PS_GEOMETRIC 0x00010000UL
#define BS_SOLID 0
#define BS_HATCHED 2
#define HS_HORIZONTAL 0
#define SIZE 8

#define WM_ERASEBKGND 0x0014U
#define WM_CTLCOLORMSGBOX 0x0132U
#define WM_CTLCOLORSTATIC 0x0138U
#define WS_OVERLAPPEDWINDOW 0x00CF0000UL
#define WS_CHILD 0x40000000UL
#define WS_VISIBLE 0x10000000UL
#define BS_CHECKBOX 0x0002UL
#define BS_GROUPBOX 0x0007UL
#define BS_OWNERDRAW 0x000BUL
#define ES_MULTILINE 0x0004UL
#define CBS_DROPDOWNLIST 0x0003UL
#define BUTTON_FACE RGB(0xC0, 0xC0, 0xC0)

/* Entries 0 to 3 of the default palette and of the two the program makes. */
static const LOGPALETTE4 made[2] = {
    {0x300, 4, {{10, 20, 30, 0}, {40, 50, 60, 0}, {70, 80, 90, 0}, {100, 110, 120, 0}}},
    {0x300, 4, {{15, 25, 35, 0}, {45, 55, 65, 0}, {75, 85, 95, 0}, {105, 115, 125, 0}}},
};
static const unsigned long entries[3][4] = {
    {RGB(0, 0, 0), RGB(128, 0, 0), RGB(0, 128, 0), RGB(128, 128, 0)},
    {RGB(10, 20, 30), RGB(40, 50, 60), RGB(70, 80, 90), RGB(100, 110, 120)},
    {RGB(15, 25, 35), RGB(45, 55, 65), RGB(75, 85, 95), RGB(105, 115, 125)},
};
static const RECT whole = {0, 0, SIZE, SIZE};

static void *palettes[3];
/* What draws in entry 1, 2 or 3 of whichever palette. */
static void *pen;
static void *wide_pen;
static void *brush;

static void clear(void *dc)
{
    PatBlt(dc, 0, 0, SIZE, SIZE, WHITENESS);
}

/* The brush by the four calls that lay one, each on a white square. */
static int fills(void *dc, const unsigned long *entry)
{
    int right;

    clear(dc);
    FillRect(dc, &whole, brush);
    right = GetPixel(dc, 4, 4) == entry[2];
    clear(dc);
    FrameRect(dc, &whole, brush);
    right = right && GetPixel(dc, 0, 4) == entry[2] && GetPixel(dc, 4, 4) == WHITE;
    clear(dc);
    SelectObject(dc, brush);
    PatBlt(dc, 0, 0, SIZE, SIZE, PATCOPY);
    right = right && GetPixel(dc, 4, 4) == entry[2];
    clear(dc);
    SelectObject(dc, pen);
    Rectangle(dc, 0, 0, SIZE, SIZE);

    return right && GetPixel(dc, 4, 4) == entry[2] && GetPixel(dc, 0, 0) == entry[1];
}

static int lines(void *dc, const unsigned long *entry)
{
    int right;

    clear(dc);
    SelectObject(dc, pen);
    MoveToEx(dc, 0, 1, 0);
    LineTo(dc, SIZE, 1);
    right = GetPixel(dc, 4, 1) == entry[1];
    SelectObject(dc, wide_pen);
    MoveToEx(dc, 0, 5, 0);
    LineTo(dc, SIZE, 5);

    return right && GetPixel(dc, 4, 5) == entry[3];
}

/* A hatch of one row in eight: that row in the entry, the rest in the background colour. */
static int hatched(void *dc, void *hatch, const unsigned long *entry)
{
    int in_entry = 0;
    int white = 0;
    int y;

    clear(dc);
    FillRect(dc, &whole, hatch);
    for (y = 0; y < SIZE; y++) {
        in_entry += GetPixel(dc, 4, y) == entry[2];
        white += GetPixel(dc, 4, y) == WHITE;
    }

    return in_entry == 1 && white == SIZE - 1;
}

/* The other calls that make a brush of a colour. */
static int other_makers(void *dc, const unsigned long *entry)
{
    static const LOGBRUSH solid = {BS_SOLID, PALETTEINDEX(2), 0};
    static const LOGBRUSH given = {BS_HATCHED, PALETTEINDEX(2), HS_HORIZONTAL};
    void *indirect = CreateBrushIndirect(&solid);
    void *hatch = CreateHatchBrush(HS_HORIZONTAL, PALETTEINDEX(2));
    void *indirect_hatch = CreateBrushIndirect(&given);
    int right;

    clear(dc);
    FillRect(dc, &whole, indirect);
    right = GetPixel(dc, 4, 4) == entry[2] && hatched(dc, hatch, entry) &&
            hatched(dc, indirect_hatch, entry);
    DeleteObject(indirect);
    DeleteObject(hatch);
    DeleteObject(indirect_hatch);

    return right;
}

/*
 * The text and the background colour read back as they were set, and are drawn
 * as the entries: a monochrome bitmap's zeroes in the one, its ones in the other.
 */
static int colours_as_set(void *dc, const unsigned long *entry)
{
    static const unsigned char half[2] = {0x0F, 0};
    void *mono = CreateCompatibleDC(dc);
    void *bits = CreateBitmap(SIZE, 1, 1, 1, half);
    void *old = SelectObject(mono, bits);
    unsigned long text;
    unsigned long background;
    int right;

    SetTextColor(dc, PALETTEINDEX(1));
    SetBkColor(dc, PALETTEINDEX(2));
    right = GetTextColor(dc) == PALETTEINDEX(1) && GetBkColor(dc) == PALETTEINDEX(2);
    clear(dc);
    BitBlt(dc, 0, 0, SIZE, 1, mono, 0, 0, SRCCOPY);
    right = right && GetPixel(dc, 0, 0) == entry[1] && GetPixel(dc, 7, 0) == entry[2];

    text = SetTextColor(dc, RGB(1, 2, 3));
    background = SetBkColor(dc, WHITE);
    right = right && text == PALETTEINDEX(1) && background == PALETTEINDEX(2) &&
            GetTextColor(dc) == RGB(1, 2, 3) && GetBkColor(dc) == WHITE;
    SelectObject(mono, old);
    DeleteObject(bits);
    DeleteDC(mono);

    return right;
}

/* An entry past the end is a made palette's first, and black in the default one. */
static int past_the_end(void *dc, const unsigned long *entry)
{
    SetPixel(dc, 1, 1, PALETTEINDEX(4 + 16));

    return GetPixel(dc, 1, 1) == entry[0];
}

static int described(void)
{
    LOGBRUSH as_brush = {0, 0, 0};
    LOGPEN as_pen = {0, {0, 0}, 0};

    return GetObjectA(brush, sizeof(as_brush), &as_brush) == sizeof(as_brush) &&
           GetObjectA(pen, sizeof(as_pen), &as_pen) == sizeof(as_pen) &&
           as_brush.lbColor == PALETTEINDEX(2) && as_pen.lopnColor == PALETTEINDEX(1);
}

/* The parent answers every control with the brush, its DC given the second palette. */
static long __stdcall parent_proc(void *hwnd, unsigned int message, unsigned int wparam,
                                  long lparam)
{
    if (message >= WM_CTLCOLORMSGBOX && message <= WM_CTLCOLORSTATIC) {
        SelectPalette((void *) wparam, palettes[2], 0);
        return (long) brush;
    }

    return DefWindowProcA(hwnd, message, wparam, lparam);
}

/* Whether any pixel of a window's client has the colour. */
static int shows(void *window, unsigned long colour)
{
    RECT client;
    void *dc = GetDC(window);
    int found = 0;
    int x;
    int y;

    GetClientRect(window, &client);
    for (y = 0; y < client.bottom && !found; y++) {
        for (x = 0; x < client.right && !found; x++) {
            found = GetPixel(dc, x, y) == colour;
        }
    }
    ReleaseDC(window, dc);

    return found;
}

/*
 * A control of that kind, made and painted, filled with the second palette's
 * entry. It is wide enough for a scroll bar to show some of its track.
 */
static int filled(void *parent, const char *kind, const char *text, unsigned long style)
{
    void *control = CreateWindowExA(0, kind, text, WS_CHILD | WS_VISIBLE | style, 10, 10, 120, 24,
                                    parent, 0, GetModuleHandleA(0), 0);
    int right;

    UpdateWindow(control);
    right = control != 0 && shows(control, entries[2][2]);
    DestroyWindow(control);

    return right;
}

/* DefWindowProcA, asked for a control's colours, sets black on the button's face. */
static int colours_by_default(void *window)
{
    void *dc = GetDC(window);
    int right;

    SetTextColor(dc, PALETTEINDEX(1));
    SetBkColor(dc, PALETTEINDEX(2));
    DefWindowProcA(window, WM_CTLCOLORSTATIC, (unsigned int) dc, 0);
    right = GetTextColor(dc) == 0 && GetBkColor(dc) == BUTTON_FACE;
    ReleaseDC(window, dc);

    return right;
}

/* The window's class brush laid by DefWindowProcA through a DC with the second palette. */
static int erased_by_the_dc(void *window)
{
    void *dc = GetDC(window);
    int right;

    SelectPalette(dc, palettes[2], 0);
    DefWindowProcA(window, WM_ERASEBKGND, (unsigned int) dc, 0);
    right = GetPixel(dc, 5, 5) == entries[2][2];
    ReleaseDC(window, dc);

    return right;
}

/* The class's own brush is one too: a window's first erasing has the default palette. */
static unsigned long check_windows(void)
{
    WNDCLASSA window_class = {0};
    unsigned long checks = 0;
    void *parent;

    window_class.lpfnWndProc = parent_proc;
    window_class.hInstance = GetModuleHandleA(0);
    window_class.hbrBackground = brush;
    window_class.lpszClassName = "F95_PALETTE_TOOLS";
    RegisterClassA(&window_class);
    parent = CreateWindowExA(0, "F95_PALETTE_TOOLS", "", WS_OVERLAPPEDWINDOW | WS_VISIBLE, 40, 40,
                             240, 200, 0, 0, GetModuleHandleA(0), 0);
    UpdateWindow(parent);
    if (parent != 0 && shows(parent, entries[0][2]) && erased_by_the_dc(parent)) {
        checks |= APP_PALETTE_TOOLS_ERASED;
    }
    if (filled(parent, "STATIC", "", 0) && filled(parent, "BUTTON", "", BS_CHECKBOX) &&
        filled(parent, "BUTTON", "WWW", BS_GROUPBOX) &&
        filled(parent, "BUTTON", "", BS_OWNERDRAW)) {
        checks |= APP_PALETTE_TOOLS_STATICS;
    }
    if (filled(parent, "EDIT", "", 0) && filled(parent, "EDIT", "", ES_MULTILINE)) {
        checks |= APP_PALETTE_TOOLS_EDITS;
    }
    if (filled(parent, "LISTBOX", "", 0) && filled(parent, "COMBOBOX", "", CBS_DROPDOWNLIST)) {
        checks |= APP_PALETTE_TOOLS_LISTS;
    }
    if (filled(parent, "SCROLLBAR", "", 0)) {
        checks |= APP_PALETTE_TOOLS_BAR;
    }
    if (colours_by_default(parent)) {
        checks |= APP_PALETTE_TOOLS_BY_DEFAULT;
    }
    DestroyWindow(parent);

    return checks;
}

void mainCRTStartup(void)
{
    static const LOGBRUSH wide = {BS_SOLID, PALETTEINDEX(3), 0};
    unsigned long checks = APP_PALETTE_TOOLS_FILLS | APP_PALETTE_TOOLS_LINES |
                           APP_PALETTE_TOOLS_MAKERS | APP_PALETTE_TOOLS_AS_SET |
                           APP_PALETTE_TOOLS_PAST_END;
    void *screen = GetDC(0);
    void *dc = CreateCompatibleDC(screen);
    void *bitmap = CreateCompatibleBitmap(screen, SIZE, SIZE);
    void *old_bitmap = SelectObject(dc, bitmap);
    void *old_pen;
    void *old_brush;
    int round;

    ReleaseDC(0, screen);
    palettes[0] = GetStockObject(DEFAULT_PALETTE);
    palettes[1] = CreatePalette(&made[0]);
    palettes[2] = CreatePalette(&made[1]);
    pen = CreatePen(PS_SOLID, 1, PALETTEINDEX(1));
    wide_pen = ExtCreatePen(PS_GEOMETRIC | PS_SOLID, 3, &wide, 0, 0);
    brush = CreateSolidBrush(PALETTEINDEX(2));
    old_pen = SelectObject(dc, pen);
    old_brush = SelectObject(dc, brush);

    /* The same tools throughout: only the palette in the DC changes. */
    for (round = 0; round < 3; round++) {
        SelectPalette(dc, palettes[round], 0);
        if (!fills(dc, entries[round])) {
            checks &= ~(unsigned long) APP_PALETTE_TOOLS_FILLS;
        }
        if (!lines(dc, entries[round])) {
            checks &= ~(unsigned long) APP_PALETTE_TOOLS_LINES;
        }
        if (!other_makers(dc, entries[round])) {
            checks &= ~(unsigned long) APP_PALETTE_TOOLS_MAKERS;
        }
        if (!colours_as_set(dc, entries[round])) {
            checks &= ~(unsigned long) APP_PALETTE_TOOLS_AS_SET;
        }
        if (!past_the_end(dc, entries[round])) {
            checks &= ~(unsigned long) APP_PALETTE_TOOLS_PAST_END;
        }
    }
    if (described()) {
        checks |= APP_PALETTE_TOOLS_DESCRIBED;
    }
    checks |= check_windows();

    SelectPalette(dc, palettes[0], 0);
    SelectObject(dc, old_pen);
    SelectObject(dc, old_brush);
    SelectObject(dc, old_bitmap);
    DeleteDC(dc);
    DeleteObject(bitmap);
    DeleteObject(pen);
    DeleteObject(wide_pen);
    DeleteObject(brush);
    DeleteObject(palettes[1]);
    DeleteObject(palettes[2]);

    ExitProcess(APP_CHECKS_STATUS(checks));
}
