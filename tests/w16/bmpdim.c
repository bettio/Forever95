/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The size a program gives a bitmap for its own use, in tenths of a
 * millimetre or as it likes: none at first, the one before when it is set,
 * and nothing for what is no bitmap.
 */
#include "kit.h"

const char w16_name[] = "W16BMDIM";

static void told(const char *tag, BOOL answer, const SIZE *size)
{
    w16_line(tag);
    w16_dec("answer", answer);
    w16_dec("x", size->cx);
    w16_dec("y", size->cy);
    w16_flush();
}

int w16_main(void)
{
    HDC screen = GetDC(NULL);
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 32, 16);
    SIZE size = {77, 88};

    told("new", GetBitmapDimensionEx(bitmap, &size), &size);
    told("set", SetBitmapDimensionEx(bitmap, 120, -30, &size), &size);
    told("again", SetBitmapDimensionEx(bitmap, 7, 9, &size), &size);
    SetBitmapDimensionEx(bitmap, 5, 6, NULL);
    told("last", GetBitmapDimensionEx(bitmap, &size), &size);
    size.cx = 77;
    told("wild", GetBitmapDimensionEx((HBITMAP) 0x1234, &size), &size);
    told("brush", GetBitmapDimensionEx((HBITMAP) GetStockObject(WHITE_BRUSH), &size), &size);
    DeleteObject(bitmap);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
