/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system's cursors by number, the two that only Windows 3.x's programs
 * ask for among them, and which of those of today the first is drawn like.
 */
#include "kit.h"

const char w16_name[] = "W16OLDCR";

#define WIDE 32

static BYTE bits[2][WIDE * WIDE / 8];

/* The cursor drawn on white, a bit a pixel. */
static void draw(HCURSOR cursor, BYTE *out)
{
    HDC memory = CreateCompatibleDC(NULL);
    HBITMAP bitmap = CreateBitmap(WIDE, WIDE, 1, 1, NULL);
    HBITMAP before = SelectObject(memory, bitmap);

    PatBlt(memory, 0, 0, WIDE, WIDE, WHITENESS);
    DrawIcon(memory, 0, 0, cursor);
    SelectObject(memory, before);
    GetBitmapBits(bitmap, sizeof(bits[0]), out);
    DeleteObject(bitmap);
    DeleteDC(memory);
}

static WORD like(UINT number)
{
    static const UINT known[] = {32512, 32513, 32514, 32515, 32516, 32642, 32643, 32644, 32645, 32646, 32648, 32650};
    HCURSOR cursor = LoadCursor(NULL, MAKEINTRESOURCE(number));
    UINT i;

    if (cursor == NULL) {
        return 0;
    }
    draw(cursor, bits[0]);
    for (i = 0; i < sizeof(known) / sizeof(known[0]); i++) {
        UINT at;

        draw(LoadCursor(NULL, MAKEINTRESOURCE(known[i])), bits[1]);
        for (at = 0; at < sizeof(bits[0]) && bits[0][at] == bits[1][at]; at++) {
        }
        if (at == sizeof(bits[0])) {
            return known[i];
        }
    }

    return 1;
}

int w16_main(void)
{
    w16_line("old");
    w16_dec("size", like(32640));
    w16_dec("icon", LoadCursor(NULL, MAKEINTRESOURCE(32641)) != NULL);
    w16_dec("same", LoadCursor(NULL, MAKEINTRESOURCE(32640)) == LoadCursor(NULL, MAKEINTRESOURCE(32646)));
    w16_flush();
    w16_line("new");
    w16_dec("arrow", like(32512));
    w16_dec("all", like(32646));
    w16_dec("none", like(32700));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
