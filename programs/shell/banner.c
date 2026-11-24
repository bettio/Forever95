/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * The Start menu's banner, laid out as Explorer's (pix S01: 21 pixels of
 * 808080 down the rows' left, its words read upward, the first bold in
 * C0C0C0 and the second in white, their ink ending 7 above its bottom), with
 * our own words. The words are written across a bitmap and turned a quarter
 * to stand upward, as the window system writes no turned text. A build with
 * Windows 95's assets holds Explorer's own banner, which is used instead,
 * at the bottom, the face above it.
 */

#include "shell.h"

#define BANNER_FACE 0x00808080UL
#define BANNER_FIRST 0x00C0C0C0UL
#define BANNER_SECOND 0x00FFFFFFUL
#define BANNER_MARGIN 7
#define BANNER_FONT_HEIGHT (-16)
#define SRCCOPY 0x00CC0020UL
#define IMAGE_BITMAP 0

static HGDIOBJ banner_of(HGDIOBJ picture, int width, int height)
{
    HDC screen = GetDC(0);
    HDC from = CreateCompatibleDC(screen);
    HDC to = CreateCompatibleDC(screen);
    HGDIOBJ banner = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ old_from = SelectObject(from, picture);
    HGDIOBJ old_to = SelectObject(to, banner);
    HBRUSH face = CreateSolidBrush(BANNER_FACE);
    RECT standing = {0, 0, width, height};
    BITMAP size;

    size.bmHeight = 0;
    GetObjectA(picture, sizeof(size), &size);
    FillRect(to, &standing, face);
    BitBlt(to, 0, height - (int) size.bmHeight, width, (int) size.bmHeight, from, 0, 0, SRCCOPY);
    SelectObject(from, old_from);
    SelectObject(to, old_to);
    DeleteObject(face);
    DeleteObject(picture);
    DeleteDC(from);
    DeleteDC(to);
    ReleaseDC(0, screen);

    return banner;
}

HGDIOBJ shell_banner_make(HINSTANCE instance, int width, int height)
{
    HGDIOBJ picture =
        LoadImageA(instance, MAKEINTRESOURCEA(SHELL_BITMAP_BANNER), IMAGE_BITMAP, 0, 0, 0);

    if (picture != 0) {
        return banner_of(picture, width, height);
    }

    HDC screen = GetDC(0);
    HDC across = CreateCompatibleDC(screen);
    HDC up = CreateCompatibleDC(screen);
    HGDIOBJ flat = CreateCompatibleBitmap(screen, height, width);
    HGDIOBJ banner = CreateCompatibleBitmap(screen, width, height);
    HGDIOBJ old_across = SelectObject(across, flat);
    HGDIOBJ old_up = SelectObject(up, banner);
    HGDIOBJ bold = CreateFontA(BANNER_FONT_HEIGHT, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               ANSI_CHARSET, 0, 0, 0, 0, "Arial");
    HBRUSH face = CreateSolidBrush(BANNER_FACE);
    RECT lying = {0, 0, height, width};
    RECT standing = {0, 0, width, height};
    SIZE first;

    FillRect(across, &lying, face);
    FillRect(up, &standing, face);
    SelectObject(across, bold);
    SetBkMode(across, TRANSPARENT);
    first.cx = 0;
    first.cy = 0;
    GetTextExtentPoint32A(across, "Forever", 7, &first);
    SetTextColor(across, BANNER_FIRST);
    TextOutA(across, BANNER_MARGIN, 0, "Forever", 7);
    SetTextColor(across, BANNER_SECOND);
    TextOutA(across, BANNER_MARGIN + (int) first.cx, 0, "95", 2);

    /* What lies across from its left stands upward from the banner's bottom. */
    for (int x = 0; x < height; x++) {
        for (int y = 0; y < width; y++) {
            DWORD color = GetPixel(across, x, y);

            if (color != BANNER_FACE) {
                SetPixel(up, y, height - 1 - x, color);
            }
        }
    }

    SelectObject(across, old_across);
    SelectObject(up, old_up);
    DeleteObject(flat);
    DeleteObject(face);
    DeleteObject(bold);
    DeleteDC(across);
    DeleteDC(up);
    ReleaseDC(0, screen);

    return banner;
}
