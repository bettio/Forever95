/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * GDI's objects and a DC's state through a 16-bit program: a pen, a brush,
 * a font and a bitmap made and read back by GetObject as 16-bit structures,
 * whole and cut short; selections into a memory DC and back; its colours
 * and mode saved and restored; a clipping region; the screen's sizes.
 */
#include "kit.h"

const char w16_name[] = "W16GDI";

static BYTE bits[8] = {0xF0, 0, 0x0F, 0, 0xAA, 0, 0x55, 0};
static LOGFONT font;
static LOGFONT back;
static const char face[] = "MS Sans Serif";

int w16_main(void)
{
    HDC dc = CreateCompatibleDC(NULL);
    HPEN pen = CreatePen(PS_SOLID, 3, RGB(1, 2, 3));
    HBRUSH brush = CreateSolidBrush(RGB(10, 20, 30));
    HBITMAP bitmap = CreateBitmap(8, 4, 1, 1, bits);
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
    w16_flush();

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
