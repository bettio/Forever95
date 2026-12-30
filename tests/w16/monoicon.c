/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A coloured icon drawn on a black-and-white bitmap, on white and on black:
 * its white pixels alone come out white, bright ones do not; and one drawn
 * from its two colours. Each picture as its rows of bits.
 */
#include "kit.h"

const char w16_name[] = "W16MICON";

static HDC mono;
static HBITMAP flat;

/* The first eight rows, sixteen pixels of each. */
static void picture(const char *tag, const char *ground)
{
    static WORD bits[32];
    int y;

    GetBitmapBits(flat, sizeof(bits), bits);
    w16_line(tag);
    w16_text("on", ground);
    for (y = 0; y < 8; y++) {
        w16_hex("r", bits[y * 2] << 8 | bits[y * 2] >> 8, 4);
    }
    w16_flush();
}

static void drawn(const char *tag, HICON icon)
{
    PatBlt(mono, 0, 0, 32, 32, WHITENESS);
    DrawIcon(mono, 0, 0, icon);
    picture(tag, "white");
    PatBlt(mono, 0, 0, 32, 32, BLACKNESS);
    DrawIcon(mono, 3, 2, icon);
    picture(tag, "black");
}

int w16_main(void)
{
    static const COLORREF colors[] = {RGB(255, 255, 255), RGB(0, 0, 0),     RGB(255, 255, 0),
                                      RGB(254, 254, 254), RGB(128, 0, 255), RGB(192, 192, 192),
                                      RGB(255, 255, 255), RGB(0, 255, 255)};
    static BYTE mask[128];
    static BYTE plain[128];
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HDC screen = GetDC(NULL);
    HDC work = CreateCompatibleDC(screen);
    HBITMAP colored = CreateCompatibleBitmap(screen, 32, 32);
    HBITMAP old = SelectObject(work, colored);
    HICON icon;
    BITMAP bitmap;
    HGLOBAL block;
    LPBYTE bits;
    int x;
    int y;

    mono = CreateCompatibleDC(screen);
    flat = CreateBitmap(32, 32, 1, 1, NULL);
    SelectObject(mono, flat);
    PatBlt(work, 0, 0, 32, 32, BLACKNESS);
    for (y = 0; y < 8; y++) {
        for (x = 0; x < 12; x++) {
            SetPixel(work, x, y, colors[(x + y) & 7]);
        }
    }
    for (x = 0; x < sizeof(mask); x++) {
        mask[x] = (x & 3) == 0 ? 0 : 0xFF;
        plain[x] = (x & 3) == 0 ? 0x5A : 0x81;
    }
    SelectObject(work, old);
    GetObject(colored, sizeof(bitmap), &bitmap);
    block = GlobalAlloc(GMEM_MOVEABLE, (DWORD) bitmap.bmWidthBytes * 32L);
    bits = GlobalLock(block);
    GetBitmapBits(colored, (DWORD) bitmap.bmWidthBytes * 32L, bits);
    icon = CreateIcon(instance, 32, 32, (BYTE) bitmap.bmPlanes, (BYTE) bitmap.bmBitsPixel, mask,
                      bits);
    drawn("colors", icon);
    DestroyIcon(icon);
    icon = CreateIcon(instance, 32, 32, 1, 1, mask, plain);
    drawn("two", icon);
    DestroyIcon(icon);
    GlobalUnlock(block);
    GlobalFree(block);
    DeleteDC(mono);
    DeleteDC(work);
    DeleteObject(flat);
    DeleteObject(colored);
    ReleaseDC(NULL, screen);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
