/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * Palettes a program makes keep their entries (ADR-250): CreatePalette,
 * GetPaletteEntries, SetPaletteEntries, ResizePalette and
 * GetNearestPaletteIndex, as Paint uses them for its colour box; a
 * PALETTEINDEX colour drawn through a DC's palette; and AnimatePalette, which
 * changes the entries made for it alone. It reports through its exit status
 * (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned char peRed;
    unsigned char peGreen;
    unsigned char peBlue;
    unsigned char peFlags;
} PALETTEENTRY;

typedef struct
{
    unsigned short palVersion;
    unsigned short palNumEntries;
    PALETTEENTRY palPalEntry[3];
} LOGPALETTE3;

__declspec(dllimport) void *__stdcall GetDC(void *hWnd);
__declspec(dllimport) int __stdcall ReleaseDC(void *hWnd, void *hDC);
__declspec(dllimport) void *__stdcall CreatePalette(const LOGPALETTE3 *plpal);
__declspec(dllimport) unsigned int __stdcall GetPaletteEntries(void *hpal, unsigned int iStartIndex,
                                                               unsigned int nEntries,
                                                               PALETTEENTRY *lppe);
__declspec(dllimport) int __stdcall AnimatePalette(void *hPal, unsigned int iStartIndex,
                                                   unsigned int cEntries, const PALETTEENTRY *ppe);
__declspec(dllimport) unsigned int __stdcall SetPaletteEntries(void *hpal, unsigned int iStart,
                                                               unsigned int cEntries,
                                                               const PALETTEENTRY *lppe);
__declspec(dllimport) int __stdcall ResizePalette(void *hpal, unsigned int nEntries);
__declspec(dllimport) unsigned int __stdcall GetNearestPaletteIndex(void *hpal,
                                                                    unsigned long crColor);
__declspec(dllimport) void *__stdcall GetStockObject(int fnObject);
__declspec(dllimport) int __stdcall DeleteObject(void *hObject);
__declspec(dllimport) void *__stdcall CreateCompatibleDC(void *hdc);
__declspec(dllimport) int __stdcall DeleteDC(void *hdc);
__declspec(dllimport) void *__stdcall CreateCompatibleBitmap(void *hdc, int nWidth, int nHeight);
__declspec(dllimport) void *__stdcall SelectObject(void *hdc, void *hgdiobj);
__declspec(dllimport) void *__stdcall SelectPalette(void *hdc, void *hpal, int bForceBackground);
__declspec(dllimport) unsigned long __stdcall SetPixel(void *hdc, int X, int Y,
                                                       unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetPixel(void *hdc, int nXPos, int nYPos);
__declspec(dllimport) unsigned long __stdcall SetTextColor(void *hdc, unsigned long crColor);
__declspec(dllimport) unsigned long __stdcall GetTextColor(void *hdc);

#define DEFAULT_PALETTE 15
#define PC_RESERVED 0x01
#define CLR_INVALID 0xFFFFFFFFUL
#define RGB(r, g, b) ((unsigned long) (r) | ((unsigned long) (g) << 8) | ((unsigned long) (b) << 16))
#define PALETTEINDEX(i) (0x01000000UL | (unsigned long) (i))

static unsigned long checks;
static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int entry_is(const PALETTEENTRY *entry, int r, int g, int b)
{
    return entry->peRed == r && entry->peGreen == g && entry->peBlue == b;
}

/*
 * AnimatePalette changes the entries marked PC_RESERVED and leaves the others
 * (PROVISIONAL), no further than the palette goes; it answers TRUE whatever it
 * is given.
 */
static unsigned long check_animate(void)
{
    static const LOGPALETTE3 moving = {
        0x300, 3, {{1, 2, 3, PC_RESERVED}, {4, 5, 6, 0}, {7, 8, 9, PC_RESERVED}}};
    static const PALETTEENTRY given[4] = {{20, 0, 0, PC_RESERVED},
                                          {30, 0, 0, PC_RESERVED},
                                          {40, 0, 0, PC_RESERVED},
                                          {50, 0, 0, PC_RESERVED}};
    PALETTEENTRY read[3];
    void *palette;
    int all;
    int past;
    int nothing;
    int first;

    CALL(palette = CreatePalette(&moving));
    CALL(all = AnimatePalette(palette, 0, 3, given));
    CALL(GetPaletteEntries(palette, 0, 3, read));
    first = entry_is(&read[0], 20, 0, 0) && entry_is(&read[1], 4, 5, 6) &&
            entry_is(&read[2], 40, 0, 0);
    CALL(past = AnimatePalette(palette, 2, 4, given));
    CALL(GetPaletteEntries(palette, 0, 3, read));
    CALL(nothing = AnimatePalette((void *) 0x1234, 0, 1, given));
    DeleteObject(palette);

    return palette != 0 && all == 1 && past == 1 && nothing == 1 && first &&
                   entry_is(&read[0], 20, 0, 0) && entry_is(&read[2], 20, 0, 0)
               ? APP_GUI_PAL_ANIMATE
               : 0;
}

void mainCRTStartup(void)
{
    static const LOGPALETTE3 twin_entries = {
        0x300, 3, {{10, 20, 30, 0}, {10, 20, 30, 0}, {200, 0, 0, 0}}};
    void *twins;
    unsigned int tie;
    static const LOGPALETTE3 logical = {0x300, 3, {{200, 0, 0, 0}, {0, 150, 0, 0}, {0, 0, 100, 0}}};
    static const PALETTEENTRY fresh[2] = {{10, 20, 30, 0}, {40, 50, 60, 0}};
    PALETTEENTRY read[6];
    void *palette;
    unsigned int count;
    unsigned int copied;
    unsigned int set;
    unsigned int refused;
    int grown;
    int shrunk;
    unsigned int grown_count;
    unsigned int shrunk_count;
    unsigned int nearest;
    unsigned int nowhere;
    void *screen;
    void *memory;
    void *bitmap;
    unsigned long pixel;
    unsigned long text;

    CALL(palette = CreatePalette(&logical));
    CALL(count = GetPaletteEntries(palette, 0, 0, 0));
    app_fill(read, 0x55, sizeof(read));
    CALL(copied = GetPaletteEntries(palette, 0, 3, read));
    if (palette != 0 && count == 3 && copied == 3 && entry_is(&read[0], 200, 0, 0) &&
        entry_is(&read[1], 0, 150, 0) && entry_is(&read[2], 0, 0, 100)) {
        checks |= APP_GUI_PAL_CREATE;
    }

    CALL(set = SetPaletteEntries(palette, 1, 5, fresh));
    CALL(refused = SetPaletteEntries(GetStockObject(DEFAULT_PALETTE), 0, 1, fresh));
    CALL(GetPaletteEntries(palette, 0, 3, read));
    if (set == 2 && refused == 0 && entry_is(&read[0], 200, 0, 0) &&
        entry_is(&read[1], 10, 20, 30) && entry_is(&read[2], 40, 50, 60)) {
        checks |= APP_GUI_PAL_SET;
    }

    CALL(grown = ResizePalette(palette, 5));
    CALL(grown_count = GetPaletteEntries(palette, 0, 0, 0));
    app_fill(read, 0x55, sizeof(read));
    CALL(GetPaletteEntries(palette, 0, 5, read));
    CALL(shrunk = ResizePalette(palette, 2));
    CALL(shrunk_count = GetPaletteEntries(palette, 0, 0, 0));
    if (grown && shrunk && grown_count == 5 && shrunk_count == 2 && entry_is(&read[4], 0, 0, 0) &&
        entry_is(&read[2], 40, 50, 60)) {
        checks |= APP_GUI_PAL_RESIZE;
    }

    CALL(nearest = GetNearestPaletteIndex(palette, RGB(12, 22, 28)));
    CALL(nowhere = GetNearestPaletteIndex((void *) 0x1234, RGB(0, 0, 0)));
    /* Two entries as near: the first is the answer (PROVISIONAL: Q100GDI). */
    CALL(twins = CreatePalette(&twin_entries));
    CALL(tie = GetNearestPaletteIndex(twins, RGB(10, 20, 30)));
    DeleteObject(twins);
    if (nearest == 1 && nowhere == CLR_INVALID && tie == 0) {
        checks |= APP_GUI_PAL_NEAREST;
    }

    CALL(screen = GetDC(0));
    CALL(memory = CreateCompatibleDC(screen));
    CALL(bitmap = CreateCompatibleBitmap(screen, 4, 4));
    SelectObject(memory, bitmap);
    SelectPalette(memory, palette, 0);
    CALL(SetPixel(memory, 1, 1, PALETTEINDEX(1)));
    CALL(pixel = GetPixel(memory, 1, 1));
    CALL(SetTextColor(memory, PALETTEINDEX(0)));
    CALL(text = GetTextColor(memory));
    /* The colour is drawn as the entry's and read back as it was set (Q100PAL pidxc). */
    if (pixel == RGB(10, 20, 30) && text == PALETTEINDEX(0)) {
        checks |= APP_GUI_PAL_INDEX_COLOR;
    }
    SelectPalette(memory, GetStockObject(DEFAULT_PALETTE), 0);
    DeleteDC(memory);
    DeleteObject(bitmap);
    ReleaseDC(0, screen);
    CALL(DeleteObject(palette));

    checks |= check_animate();
    if (stack_balanced) {
        checks |= APP_GUI_PAL_STACK_BALANCE;
    }

    ExitProcess(APP_CHECKS_STATUS(checks));
}
