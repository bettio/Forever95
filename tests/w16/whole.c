/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Texts of thousands of characters, with widths of the program's and without,
 * and figures of a thousand points. How far the current position goes says how
 * much of a text was drawn.
 */
#include "kit.h"

const char w16_name[] = "W16WHOLE";

#define MOST 3000
#define NARROW 3
#define WIDE 300

static char text[MOST];
static int widths[MOST];
static POINT points[1024];

/* The last character counts with its own width, whatever the program's says: it is given that. */
static void drawn(HDC hdc, int count, int spaced)
{
    DWORD at;

    widths[count - 1] = (int) LOWORD(GetTextExtent(hdc, text + count - 1, 1));
    MoveTo(hdc, 5, 3);
    w16_line("text");
    w16_dec("count", count);
    w16_dec("spaced", spaced);
    w16_dec("answer", ExtTextOut(hdc, 0, 0, 0, NULL, text, count, spaced ? (LPINT) widths : NULL));
    at = GetCurrentPosition(hdc);
    w16_dec("x", (int) LOWORD(at));
    w16_dec("y", (int) HIWORD(at));
    w16_flush();
    widths[count - 1] = NARROW;
}

static void figures(HDC hdc, int count)
{
    int at;

    for (at = 0; at < count; at++) {
        points[at].x = (at & 1) != 0 ? 20 : 2;
        points[at].y = at % 60;
    }
    w16_line("points");
    w16_dec("count", count);
    w16_dec("polygon", Polygon(hdc, points, count));
    w16_dec("polyline", Polyline(hdc, points, count));
    w16_flush();
}

int w16_main(void)
{
    static const int counts[] = {256, 257, 300, 1000, MOST};
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    HBITMAP picture = CreateCompatibleBitmap(screen, 200, 80);
    HBITMAP was = SelectObject(hdc, picture);
    int at;

    for (at = 0; at < MOST; at++) {
        text[at] = (char) ('A' + at % 26);
        widths[at] = NARROW;
    }
    widths[5] = WIDE;
    SetTextAlign(hdc, TA_UPDATECP);
    for (at = 0; at < sizeof(counts) / sizeof(counts[0]); at++) {
        drawn(hdc, counts[at], 0);
        drawn(hdc, counts[at], 1);
    }
    figures(hdc, 512);
    figures(hdc, 513);
    figures(hdc, 1024);
    SelectObject(hdc, was);
    DeleteObject(picture);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
