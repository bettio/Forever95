/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Small questions of GDI's and KERNEL's: where a DC's pen is, whether a
 * rectangle touches a region, and whether a text can be read.
 */
#include "kit.h"

const char w16_name[] = "W16ASKS";

static void inside(const char *key, HRGN region, int l, int t, int r, int b)
{
    RECT rect;

    SetRect(&rect, l, t, r, b);
    w16_dec(key, RectInRegion(region, &rect) != 0);
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HRGN region = CreateRectRgn(10, 10, 30, 30);
    HGLOBAL block = GlobalAlloc(GMEM_MOVEABLE, 32);
    LPSTR text = GlobalLock(block);
    POINT point;
    int index;

    w16_line("pen");
    w16_dec("first", GetCurrentPositionEx(dc, &point));
    w16_dec("x", point.x);
    w16_dec("y", point.y);
    MoveTo(dc, 3, 4);
    LineTo(dc, 7, 9);
    GetCurrentPositionEx(dc, &point);
    w16_dec("x", point.x);
    w16_dec("y", point.y);
    w16_flush();
    w16_line("region");
    inside("within", region, 12, 12, 14, 14);
    inside("around", region, 0, 0, 50, 50);
    inside("beside", region, 30, 10, 40, 20);
    inside("last", region, 29, 29, 40, 40);
    inside("empty", region, 15, 15, 15, 20);
    inside("turned", region, 14, 14, 12, 12);
    w16_flush();
    for (index = 0; index < 32; index++) {
        text[index] = 'a';
    }
    w16_line("text");
    w16_dec("null", IsBadStringPtr(NULL, 5) != 0);
    w16_dec("null_none", IsBadStringPtr(NULL, 0) != 0);
    w16_dec("good", IsBadStringPtr("good", 500) != 0);
    w16_dec("no_end", IsBadStringPtr(text, 500) != 0);
    w16_dec("whole", IsBadStringPtr(text, 32) != 0);
    w16_dec("less", IsBadStringPtr(text, 31) != 0);
    w16_dec("part", IsBadStringPtr(text, 10) != 0);
    w16_dec("none", IsBadStringPtr(text, 0) != 0);
    text[31] = 0;
    w16_dec("ended", IsBadStringPtr(text, 500) != 0);
    w16_dec("wild", IsBadStringPtr((LPSTR) MAKELP(0x1234, 0), 5) != 0);
    w16_flush();
    GlobalUnlock(block);
    GlobalFree(block);
    DeleteObject(region);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
