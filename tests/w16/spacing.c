/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Text spread to a width: pixels shared among the blanks, pixels after every
 * character, and what a raster face answers where only an outline one has
 * something to say. How far text drawn closer together reaches is GDI32's to
 * say, and is not asked here.
 */
#include "kit.h"

const char w16_name[] = "W16SPACE";

static void width(const char *tag, HDC dc, const char *text)
{
    DWORD extent = GetTextExtent(dc, text, lstrlen(text));

    w16_line(tag);
    w16_dec("w", LOWORD(extent));
    w16_dec("h", HIWORD(extent));
    w16_dec("extra", GetTextCharacterExtra(dc));
    w16_flush();
}

int w16_main(void)
{
    static ABC widths[4];
    OUTLINETEXTMETRIC outline;
    HDC dc = CreateCompatibleDC(NULL);
    HFONT font = CreateFont(-11, 0, 0, 0, FW_NORMAL, 0, 0, 0, ANSI_CHARSET, 0, 0, 0,
                            VARIABLE_PITCH | FF_SWISS, "MS Sans Serif");

    SelectObject(dc, font);
    width("plain", dc, "one two three");
    w16_line("justify");
    w16_dec("set", SetTextJustification(dc, 8, 2));
    w16_flush();
    width("first", dc, "one two");
    width("second", dc, " three");
    width("noblank", dc, "three");
    w16_line("none");
    w16_dec("set", SetTextJustification(dc, 0, 0));
    w16_flush();
    width("again", dc, "one two three");
    w16_line("extra");
    w16_dec("before", SetTextCharacterExtra(dc, 3));
    w16_flush();
    width("spread", dc, "one two three");
    w16_line("closer");
    w16_dec("before", SetTextCharacterExtra(dc, -1));
    w16_flush();
    w16_line("told");
    w16_dec("extra", GetTextCharacterExtra(dc));
    w16_flush();
    w16_line("closest");
    w16_dec("before", SetTextCharacterExtra(dc, -3));
    w16_flush();
    w16_line("open");
    w16_dec("before", SetTextCharacterExtra(dc, 0));
    w16_dec("then", GetTextCharacterExtra(dc));
    w16_flush();
    w16_line("bad");
    w16_dec("justify", SetTextJustification((HDC) 0x7777, 7, 2));
    w16_hex("extra", (WORD) SetTextCharacterExtra((HDC) 0x7777, 3), 4);
    w16_hex("told", (WORD) GetTextCharacterExtra((HDC) 0x7777), 4);
    w16_flush();
    widths[0].abcA = 77;
    w16_line("raster");
    w16_dec("abc", GetCharABCWidths(dc, 'a', 'd', widths));
    w16_dec("kept", widths[0].abcA);
    w16_dec("outline", GetOutlineTextMetrics(dc, sizeof(outline), &outline) != 0);
    w16_dec("size", GetOutlineTextMetrics(dc, 0, NULL) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
