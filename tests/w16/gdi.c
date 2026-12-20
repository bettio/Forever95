/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's objects and a DC's state through a 16-bit program: a pen, a brush, a
 * font and a bitmap made and read back by GetObject as 16-bit structures,
 * whole and cut short; selections into a memory DC and back; its colours and
 * mode saved and restored; a clipping region; the screen's sizes, and its
 * counts of colours, brushes and pens as a 16-bit program is answered above 8
 * bits a pixel (2048; PROVISIONAL), through a memory DC and through the
 * desktop window's DC, which is given back. Then drawing on a 32-bit bitmap
 * and copying it, the System font's TEXTMETRIC as 16-bit words, text extents
 * packed and as a SIZE, and an opaque ExtTextOut's rectangle read back. Then a
 * palette made, selected and realized; the system palette's first entries; and
 * a DIB whose bits fill a huge block past its first 64 KiB, its top row in the
 * second.
 */
#include "kit.h"

const char w16_name[] = "W16GDI";

static BYTE bits[8] = {0xF0, 0, 0x0F, 0, 0xAA, 0, 0x55, 0};
static LOGFONT font;
static LOGFONT back;
static BYTE roomy[64];
static const char face[] = "MS Sans Serif";
static const char hello[] = "Hello";
static int widths[5] = {10, 10, 10, 10, 10};
static char face_name[32];

static struct
{
    WORD version;
    WORD count;
    PALETTEENTRY entries[2];
} logpal = {0x300, 2, {{255, 0, 0, 0}, {0, 0, 255, 0}}};

static struct
{
    BITMAPINFOHEADER header;
    RGBQUAD colors[2];
} dib_info = {{sizeof(BITMAPINFOHEADER), 256, 257, 1, 8, BI_RGB, 0, 0, 0, 2, 0},
              {{0, 0, 255, 0}, {255, 0, 0, 0}}};

static void palettes(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HPALETTE pal = CreatePalette((LOGPALETTE FAR *) &logpal);
    PALETTEENTRY system[2];
    HPALETTE old;
    WORD count = 0;
    HGLOBAL block;
    BYTE FAR *bits;
    BYTE FAR *top;
    HBITMAP dib;
    HGDIOBJ old_bitmap;
    BITMAP shape;
    int i;

    w16_line("palette");
    w16_dec("size", GetObject(pal, sizeof(count), &count));
    w16_dec("entries", count);
    old = SelectPalette(dc, pal, FALSE);
    w16_dec("old_default", old == GetStockObject(DEFAULT_PALETTE));
    w16_dec("realized", RealizePalette(dc));
    w16_dec("system", GetSystemPaletteEntries(dc, 0, 2, system));
    w16_dec("second_red", system[1].peRed);
    w16_dec("back", SelectPalette(dc, old, FALSE) == pal);
    w16_dec("deleted", DeleteObject(pal));
    w16_flush();

    block = GlobalAlloc(GMEM_MOVEABLE | GMEM_ZEROINIT, 65792L);
    bits = (BYTE FAR *) GlobalLock(block);
    top = (BYTE FAR *) MAKELP(SELECTOROF(bits) + 8, 0);
    for (i = 0; i < 256; i++) {
        bits[i] = 1;
    }
    top[5] = 1;
    dib = CreateDIBitmap(screen, &dib_info.header, CBM_INIT, bits, (BITMAPINFO FAR *) &dib_info,
                         DIB_RGB_COLORS);
    GetObject(dib, sizeof(shape), &shape);
    old_bitmap = SelectObject(dc, dib);
    w16_line("dib");
    w16_dec("made", dib != NULL);
    w16_dec("width", shape.bmWidth);
    w16_dec("height", shape.bmHeight);
    w16_hex("top_marked", GetPixel(dc, 5, 0), 8);
    w16_hex("top_plain", GetPixel(dc, 6, 0), 8);
    w16_hex("middle", GetPixel(dc, 0, 128), 8);
    w16_hex("bottom", GetPixel(dc, 0, 256), 8);
    w16_flush();

    SelectObject(dc, old_bitmap);
    DeleteObject(dib);
    GlobalUnlock(block);
    GlobalFree(block);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
}

static void draw(void)
{
    HDC dc = CreateCompatibleDC(NULL);
    HDC copy = CreateCompatibleDC(NULL);
    HBITMAP surface = CreateBitmap(16, 16, 1, 32, NULL);
    HBITMAP target = CreateBitmap(16, 16, 1, 32, NULL);
    HGDIOBJ old_surface = SelectObject(dc, surface);
    HGDIOBJ old_target = SelectObject(copy, target);
    TEXTMETRIC tm;
    SIZE size;
    DWORD extent;
    RECT box;

    w16_line("draw");
    w16_dec("white", BitBlt(dc, 0, 0, 16, 16, NULL, 0, 0, WHITENESS));
    w16_hex("blank", GetPixel(dc, 3, 3), 8);
    w16_hex("set", SetPixel(dc, 3, 3, RGB(10, 20, 30)), 8);
    w16_hex("got", GetPixel(dc, 3, 3), 8);
    w16_flush();
    w16_line("draw_line");
    w16_hex("old_pos", MoveTo(dc, 1, 5), 8);
    w16_dec("line", LineTo(dc, 9, 5));
    w16_hex("pos", GetCurrentPosition(dc), 8);
    w16_hex("on_line", GetPixel(dc, 4, 5), 8);
    w16_hex("past_end", GetPixel(dc, 9, 5), 8);
    w16_dec("blt", BitBlt(copy, 0, 0, 16, 16, dc, 0, 0, SRCCOPY));
    w16_hex("copied", GetPixel(copy, 3, 3), 8);
    w16_flush();

    w16_line("metrics");
    w16_dec("got", GetTextMetrics(dc, &tm));
    w16_dec("height", tm.tmHeight);
    w16_dec("ascent", tm.tmAscent);
    w16_dec("descent", tm.tmDescent);
    w16_dec("internal", tm.tmInternalLeading);
    w16_dec("external", tm.tmExternalLeading);
    w16_dec("ave", tm.tmAveCharWidth);
    w16_dec("max", tm.tmMaxCharWidth);
    w16_dec("weight", tm.tmWeight);
    w16_flush();
    w16_line("metrics_chars");
    w16_hex("first", tm.tmFirstChar, 2);
    w16_hex("last", tm.tmLastChar, 2);
    w16_hex("default", tm.tmDefaultChar, 2);
    w16_hex("break", tm.tmBreakChar, 2);
    w16_hex("pitch_family", tm.tmPitchAndFamily, 2);
    w16_dec("charset", tm.tmCharSet);
    w16_dec("overhang", tm.tmOverhang);
    w16_dec("aspect_x", tm.tmDigitizedAspectX);
    w16_dec("aspect_y", tm.tmDigitizedAspectY);
    w16_flush();

    extent = GetTextExtent(dc, hello, 5);
    w16_line("extent");
    w16_dec("cx_positive", LOWORD(extent) > 0);
    w16_dec("cy_is_height", HIWORD(extent) == (WORD) tm.tmHeight);
    w16_dec("point", GetTextExtentPoint(dc, hello, 5, &size));
    w16_dec("same", size.cx == (int) LOWORD(extent) && size.cy == (int) HIWORD(extent));
    w16_dec("face_ok", GetTextFace(dc, sizeof(face_name), face_name) > 0);
    w16_text("face", face_name);
    w16_flush();

    SetRect(&box, 4, 4, 12, 12);
    SetBkColor(dc, RGB(0, 0, 255));
    w16_line("text");
    w16_dec("opaque", ExtTextOut(dc, 0, 0, ETO_OPAQUE, &box, hello, 0, NULL));
    w16_hex("inside", GetPixel(dc, 11, 11), 8);
    w16_hex("outside", GetPixel(dc, 12, 12), 8);
    w16_dec("widths", ExtTextOut(dc, 0, 0, 0, NULL, hello, 5, widths));
    w16_dec("text_out", TextOut(dc, 0, 0, hello, 5));
    w16_flush();

    SelectObject(dc, old_surface);
    SelectObject(copy, old_target);
    DeleteDC(dc);
    DeleteDC(copy);
    DeleteObject(surface);
    DeleteObject(target);
}

int w16_main(void)
{
    HDC dc = CreateCompatibleDC(NULL);
    HPEN pen = CreatePen(PS_SOLID, 3, RGB(1, 2, 3));
    HBRUSH brush = CreateSolidBrush(RGB(10, 20, 30));
    HBITMAP bitmap = CreateBitmap(8, 4, 1, 1, bits);
    HDC desktop;
    LOGPEN pen16;
    LOGBRUSH brush16;
    BITMAP bitmap16;
    HFONT hfont;
    HGDIOBJ old;
    HRGN rgn;
    int i;

    w16_line("pen");
    w16_dec("size", GetObject(pen, sizeof(pen16), &pen16));
    w16_dec("style", pen16.lopnStyle);
    w16_dec("width", pen16.lopnWidth.x);
    w16_hex("color", pen16.lopnColor, 8);
    w16_dec("short", GetObject(pen, 4, &pen16));
    w16_flush();

    w16_line("brush");
    w16_dec("size", GetObject(brush, sizeof(brush16), &brush16));
    w16_dec("style", brush16.lbStyle);
    w16_hex("color", brush16.lbColor, 8);
    w16_dec("hatch", brush16.lbHatch);
    w16_flush();

    w16_line("bitmap");
    w16_dec("size", GetObject(bitmap, sizeof(bitmap16), &bitmap16));
    w16_dec("type", bitmap16.bmType);
    w16_dec("width", bitmap16.bmWidth);
    w16_dec("height", bitmap16.bmHeight);
    w16_dec("width_bytes", bitmap16.bmWidthBytes);
    w16_dec("planes", bitmap16.bmPlanes);
    w16_dec("bits_pixel", bitmap16.bmBitsPixel);
    w16_hex("bits", (DWORD) bitmap16.bmBits, 8);
    w16_flush();

    font.lfHeight = -13;
    font.lfWeight = 700;
    font.lfItalic = 1;
    font.lfCharSet = ANSI_CHARSET;
    font.lfPitchAndFamily = VARIABLE_PITCH | FF_SWISS;
    for (i = 0; face[i] != '\0'; i++) {
        font.lfFaceName[i] = face[i];
    }
    hfont = CreateFontIndirect(&font);
    w16_line("font");
    w16_dec("size", GetObject(hfont, sizeof(back), &back));
    w16_dec("height", back.lfHeight);
    w16_dec("weight", back.lfWeight);
    w16_dec("italic", back.lfItalic);
    w16_hex("pitch_family", back.lfPitchAndFamily, 2);
    w16_text("face", back.lfFaceName);
    w16_dec("short", GetObject(hfont, 18, &back));
    w16_dec("long", GetObject(hfont, sizeof(roomy), roomy));
    w16_flush();

    old = SelectObject(dc, pen);
    w16_line("select");
    w16_dec("old_is_black", old == GetStockObject(BLACK_PEN));
    w16_dec("back", SelectObject(dc, old) == pen);
    w16_dec("bitmap_old", SelectObject(dc, bitmap) != NULL);
    w16_dec("font_old", SelectObject(dc, hfont) == GetStockObject(SYSTEM_FONT));
    w16_flush();

    w16_line("state");
    w16_hex("bk", SetBkColor(dc, RGB(1, 1, 1)), 8);
    w16_hex("text", SetTextColor(dc, RGB(2, 2, 2)), 8);
    w16_dec("mode", SetBkMode(dc, TRANSPARENT));
    w16_dec("saved", SaveDC(dc));
    SetTextColor(dc, RGB(3, 3, 3));
    SetBkMode(dc, OPAQUE);
    w16_dec("restored", RestoreDC(dc, -1));
    w16_hex("text_back", GetTextColor(dc), 8);
    w16_hex("bk_back", GetBkColor(dc), 8);
    w16_dec("mode_back", GetBkMode(dc));
    w16_flush();

    rgn = CreateRectRgn(0, 0, 4, 2);
    w16_line("clip");
    w16_dec("kind", SelectClipRgn(dc, rgn));
    w16_dec("deleted", DeleteObject(rgn));
    w16_flush();

    w16_line("caps");
    w16_dec("horz", GetDeviceCaps(dc, HORZRES));
    w16_dec("vert", GetDeviceCaps(dc, VERTRES));
    w16_dec("logpixelsy", GetDeviceCaps(dc, LOGPIXELSY));
    w16_dec("numcolors", GetDeviceCaps(dc, NUMCOLORS));
    w16_dec("numbrushes", GetDeviceCaps(dc, NUMBRUSHES));
    w16_dec("numpens", GetDeviceCaps(dc, NUMPENS));
    w16_hex("rastercaps", (WORD) GetDeviceCaps(dc, RASTERCAPS), 4);
    w16_dec("past", GetDeviceCaps(dc, 110));
    w16_flush();

    desktop = GetDC(GetDesktopWindow());
    w16_line("desktop");
    w16_dec("made", desktop != NULL);
    w16_dec("numcolors", GetDeviceCaps(desktop, NUMCOLORS));
    w16_dec("released", ReleaseDC(GetDesktopWindow(), desktop));
    w16_flush();

    draw();
    palettes();

    w16_line("delete");
    w16_dec("unrealize", UnrealizeObject(brush));
    w16_dec("pen", DeleteObject(pen));
    w16_dec("brush", DeleteObject(brush));
    w16_dec("dc", DeleteDC(dc));
    w16_dec("font", DeleteObject(hfont));
    w16_dec("bitmap", DeleteObject(bitmap));
    w16_flush();
    return 16;
}
