/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * An icon's and a cursor's handle locked as memory: the twelve bytes that
 * describe it, its mask and its picture. A colored one is as deep as the
 * screen, so its pixels are read back through a bitmap of that depth.
 */
#include "kit.h"

const char w16_name[] = "W16ICMEM";

static BYTE mask[128];
static BYTE image[128];
static BYTE pixels[4096];

static void bytes(const char *of, const BYTE FAR *at)
{
    int index;

    w16_line("bytes");
    w16_text("of", of);
    for (index = 0; index < 8; index++) {
        w16_hex("b", at[index], 2);
    }
    w16_flush();
}

static const BYTE FAR *icon(const char *name, HGLOBAL handle, int bits)
{
    const BYTE FAR *at = (const BYTE FAR *) LockResource(handle);
    const WORD FAR *words = (const WORD FAR *) at;

    w16_line("icon");
    w16_text("name", name);
    w16_dec("locked", at != NULL);
    if (at != NULL) {
        w16_dec("same", (DWORD) GlobalLock(handle) == (DWORD) at);
        w16_dec("hot_x", words[0]);
        w16_dec("hot_y", words[1]);
        w16_dec("w", words[2]);
        w16_dec("h", words[3]);
        w16_dec("row", words[4]);
        w16_dec("planes", at[10]);
        w16_dec("deep", at[11] == bits);
        w16_dec("size", GlobalSize(handle) >= 12 + 128 + 128L * bits);
        GlobalUnlock(handle);
        GlobalUnlock(handle);
    }
    w16_flush();

    return at;
}

/* A picture as deep as the screen with four pixels of its own. */
static HBITMAP painted(HDC screen, HDC hdc)
{
    HBITMAP bitmap = CreateCompatibleBitmap(screen, 32, 32);
    HBITMAP was = SelectObject(hdc, bitmap);

    PatBlt(hdc, 0, 0, 32, 32, BLACKNESS);
    SetPixel(hdc, 0, 0, RGB(1, 2, 3));
    SetPixel(hdc, 1, 0, RGB(255, 0, 0));
    SetPixel(hdc, 0, 1, RGB(0, 0, 255));
    SetPixel(hdc, 31, 31, RGB(9, 8, 7));
    SelectObject(hdc, was);

    return bitmap;
}

static void colored(HINSTANCE instance)
{
    HDC screen = GetDC(NULL);
    HDC hdc = CreateCompatibleDC(screen);
    int bits = GetDeviceCaps(screen, BITSPIXEL);
    HBITMAP bitmap = painted(screen, hdc);
    const BYTE FAR *at;
    HICON handle;

    GetBitmapBits(bitmap, sizeof(pixels), pixels);
    handle = CreateIcon(instance, 32, 32, 1, (BYTE) bits, mask, pixels);
    at = icon("colored", (HGLOBAL) handle, bits);
    if (at != NULL) {
        HBITMAP back = CreateBitmap(32, 32, 1, bits, at + 12 + 128);
        HBITMAP was = SelectObject(hdc, back);

        bytes("mask", at + 12);
        w16_line("pixels");
        w16_hex("p", GetPixel(hdc, 0, 0), 6);
        w16_hex("p", GetPixel(hdc, 1, 0), 6);
        w16_hex("p", GetPixel(hdc, 0, 1), 6);
        w16_hex("p", GetPixel(hdc, 31, 31), 6);
        w16_hex("p", GetPixel(hdc, 2, 2), 6);
        w16_flush();
        SelectObject(hdc, was);
        DeleteObject(back);
    }
    DestroyIcon(handle);
    DeleteObject(bitmap);
    DeleteDC(hdc);
    ReleaseDC(NULL, screen);
}

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    const BYTE FAR *at;
    HICON one;
    int index;

    for (index = 0; index < 128; index++) {
        mask[index] = (BYTE) (index * 3 + 1);
        image[index] = (BYTE) (index * 5 + 2);
    }
    one = CreateIcon(instance, 32, 32, 1, 1, mask, image);
    at = icon("one", (HGLOBAL) one, 1);
    if (at != NULL) {
        bytes("mask", at + 12);
        bytes("next", at + 16);
        bytes("image", at + 12 + 128);
        bytes("end", at + 12 + 248);
    }
    colored(instance);
    icon("arrow", (HGLOBAL) LoadCursor(NULL, IDC_ARROW), 1);
    DestroyIcon(one);
    w16_line("gone");
    w16_dec("locked", LockResource((HGLOBAL) one) != NULL);
    w16_dec("size", GlobalSize((HGLOBAL) one));
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
