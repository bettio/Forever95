/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * LoadBitmap of resources of one bit a pixel: which stay black-and-white, how
 * their rows are, and what colours they take on the screen's.
 */
#include "kit.h"

const char w16_name[] = "W16MONOB";

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HDC screen = GetDC(NULL);
    HDC from = CreateCompatibleDC(screen);
    HDC to = CreateCompatibleDC(screen);
    HBITMAP paper = CreateCompatibleBitmap(screen, 16, 2);
    HBITMAP old = SelectObject(to, paper);
    int id;

    SetTextColor(to, RGB(0, 128, 0));
    SetBkColor(to, RGB(192, 192, 192));
    for (id = 1; id <= 4; id++) {
        HBITMAP loaded = LoadBitmap(instance, MAKEINTRESOURCE(id));
        BITMAP bitmap;
        static BYTE bits[128];
        int x;

        w16_line("bitmap");
        w16_dec("id", id);
        w16_dec("loaded", loaded != NULL);
        if (loaded != NULL) {
            GetObject(loaded, sizeof(bitmap), &bitmap);
            w16_dec("mono", bitmap.bmBitsPixel == 1 && bitmap.bmPlanes == 1);
            w16_dec("row", bitmap.bmWidthBytes == 2);
            if (bitmap.bmBitsPixel == 1) {
                GetBitmapBits(loaded, 4L, bits);
                w16_hex("bits", *(DWORD *) bits, 8);
            }
            SelectObject(from, loaded);
            BitBlt(to, 0, 0, 16, 2, from, 0, 0, SRCCOPY);
            for (x = 0; x < 12; x += 5) {
                w16_hex("p", GetPixel(to, x, 1), 6);
            }
            SelectObject(from, old);
            DeleteObject(loaded);
        }
        w16_flush();
    }
    SelectObject(to, old);
    DeleteObject(paper);
    DeleteDC(from);
    DeleteDC(to);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
