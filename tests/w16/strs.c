/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program's own resources, bound from strs.rc: strings from its string
 * table, and a block of bytes found, found again, loaded, locked and sized.
 */
#include "kit.h"

const char w16_name[] = "W16STRS";

int w16_main(void)
{
    static char text[40];
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HRSRC found;
    HRSRC again;
    HGLOBAL loaded;
    LPCSTR bytes;
    int length;

    length = LoadString(instance, 16, text, sizeof(text));
    w16_line("string");
    w16_dec("length", length);
    w16_text("text", text);
    w16_flush();
    length = LoadString(instance, 17, text, sizeof(text));
    w16_line("missing");
    w16_dec("length", length);
    w16_flush();

    found = FindResource(instance, MAKEINTRESOURCE(100), RT_RCDATA);
    again = FindResource(instance, MAKEINTRESOURCE(100), RT_RCDATA);
    loaded = LoadResource(instance, found);
    bytes = (LPCSTR) LockResource(loaded);
    w16_line("rcdata");
    w16_dec("found", found != 0);
    w16_dec("same", again == found);
    w16_dec("size", (long) SizeofResource(instance, found));
    w16_text("bytes", bytes != NULL ? bytes : "");
    w16_flush();
    FreeResource(loaded);
    return 16;
}
