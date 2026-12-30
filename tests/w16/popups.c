/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * ShowOwnedPopups and the owned windows of a window; IsMenu; and a cursor made
 * from bits, read as the memory that it is.
 */
#include "kit.h"

const char w16_name[] = "W16POPUP";

static HWND made(const char *title, DWORD style, HWND owner)
{
    return CreateWindow("STATIC", title, style, 0, 0, 20, 20, owner, NULL,
                        (HINSTANCE) w16_init[5], NULL);
}

int w16_main(void)
{
    static const BYTE and_bits[128] = {0xFF, 0x0F};
    static const BYTE xor_bits[128] = {0x00, 0xF0, 0x55};
    HWND owner = made("owner", WS_POPUP | WS_VISIBLE, NULL);
    HWND shown = made("shown", WS_POPUP | WS_VISIBLE, owner);
    HWND hidden = made("hidden", WS_POPUP, owner);
    HWND second = made("second", WS_POPUP | WS_VISIBLE, shown);
    HMENU menu = CreateMenu();
    HMENU popup = CreatePopupMenu();
    HCURSOR cursor;
    WORD FAR *at;
    int pass;

    for (pass = 0; pass < 2; pass++) {
        ShowOwnedPopups(owner, pass);
        w16_line(pass ? "back" : "away");
        w16_dec("owner", IsWindowVisible(owner) != 0);
        w16_dec("shown", IsWindowVisible(shown) != 0);
        w16_dec("hidden", IsWindowVisible(hidden) != 0);
        w16_dec("second", IsWindowVisible(second) != 0);
        w16_flush();
    }
    DestroyWindow(owner);
    w16_line("menu");
    w16_dec("menu", IsMenu(menu) != 0);
    w16_dec("popup", IsMenu(popup) != 0);
    DestroyMenu(popup);
    w16_dec("gone", IsMenu(popup) != 0);
    w16_dec("null", IsMenu(NULL) != 0);
    w16_flush();
    DestroyMenu(menu);
    cursor = CreateCursor((HINSTANCE) w16_init[5], 3, 5, 32, 32, and_bits, xor_bits);
    w16_line("cursor");
    w16_dec("made", cursor != NULL);
    at = (WORD FAR *) GlobalLock((HGLOBAL) cursor);
    if (at != NULL) {
        w16_dec("x", at[0]);
        w16_dec("y", at[1]);
        w16_dec("w", at[2]);
        w16_dec("h", at[3]);
        w16_dec("row", at[4]);
        w16_hex("depth", at[5], 4);
        w16_hex("and", at[6], 4);
        w16_hex("xor", at[6 + 64], 4);
        GlobalUnlock((HGLOBAL) cursor);
    }
    w16_dec("destroyed", DestroyCursor(cursor) != 0);
    w16_flush();
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
