/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A 16-bit program's own icon and cursor, from its resources (res.icon and
 * res.cursor, drawn as character art): each load answers one handle, kept
 * through DestroyIcon; DrawIcon draws them into a memory DC whose pixels
 * are read back; a missing name answers 0; IDI_ and IDC_ numbers give the
 * system's own. And FindResource answers its place 40 times over.
 */
#include "kit.h"

const char w16_name[] = "W16RES";

int w16_main(void)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HICON icon = LoadIcon(instance, MAKEINTRESOURCE(1));
    HCURSOR cursor = LoadCursor(instance, MAKEINTRESOURCE(2));
    HDC screen = GetDC(NULL);
    HDC dc = CreateCompatibleDC(screen);
    HBITMAP surface = CreateBitmap(40, 40, 1, 32, NULL);
    HGDIOBJ old = SelectObject(dc, surface);
    HRSRC first;
    int same = 0;
    int i;

    w16_line("icon");
    w16_dec("loaded", icon != NULL);
    w16_dec("same", LoadIcon(instance, MAKEINTRESOURCE(1)) == icon);
    w16_dec("missing", LoadIcon(instance, "NOSUCH") == NULL);
    w16_dec("system", LoadIcon(NULL, IDI_APPLICATION) != NULL);
    BitBlt(dc, 0, 0, 40, 40, NULL, 0, 0, WHITENESS);
    w16_dec("drawn", DrawIcon(dc, 4, 4, icon));
    w16_flush();
    w16_line("icon_pixels");
    w16_hex("corner", GetPixel(dc, 4, 4), 8);
    w16_hex("edge", GetPixel(dc, 12, 12), 8);
    w16_hex("middle", GetPixel(dc, 20, 20), 8);
    w16_hex("outside", GetPixel(dc, 38, 38), 8);
    w16_dec("destroyed", DestroyIcon(icon));
    w16_dec("kept", LoadIcon(instance, MAKEINTRESOURCE(1)) == icon);
    w16_flush();

    w16_line("cursor");
    w16_dec("loaded", cursor != NULL);
    w16_dec("same", LoadCursor(instance, MAKEINTRESOURCE(2)) == cursor);
    w16_dec("system", LoadCursor(NULL, IDC_ARROW) != NULL);
    BitBlt(dc, 0, 0, 40, 40, NULL, 0, 0, BLACKNESS);
    w16_dec("drawn", DrawIcon(dc, 0, 0, cursor));
    w16_hex("white", GetPixel(dc, 3, 4), 8);
    w16_hex("clear", GetPixel(dc, 20, 20), 8);
    w16_flush();

    first = FindResource(instance, MAKEINTRESOURCE(1), RT_GROUP_ICON);
    for (i = 0; i < 40; i++) {
        same += FindResource(instance, MAKEINTRESOURCE(1), RT_GROUP_ICON) == first;
    }
    w16_line("find");
    w16_dec("found", first != NULL);
    w16_dec("same", same);
    w16_flush();

    SelectObject(dc, old);
    DeleteObject(surface);
    DeleteDC(dc);
    ReleaseDC(NULL, screen);
    return 16;
}
