/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A resource that ends past the file's end, as a compiler may leave the last
 * one: it is found, has its whole size, and what the file lacks of it is
 * zero. The build cuts the last 20 bytes off this program's file.
 */
#include "kit.h"

const char w16_name[] = "W16CUT";

static void resource(int number)
{
    HINSTANCE instance = (HINSTANCE) w16_init[5];
    HRSRC found = FindResource(instance, MAKEINTRESOURCE(number), RT_RCDATA);
    HGLOBAL loaded;
    const BYTE FAR *bytes;
    static BYTE read[80];
    int file;
    int index;
    int zeros = 0;

    w16_line("resource");
    w16_dec("id", number);
    w16_dec("found", found != NULL);
    w16_dec("size", SizeofResource(instance, found));
    loaded = LoadResource(instance, found);
    bytes = (const BYTE FAR *) LockResource(loaded);
    w16_dec("loaded", bytes != NULL);
    if (bytes != NULL) {
        w16_dec("first", bytes[0]);
        w16_dec("there", bytes[43]);
        for (index = 44; index < 64; index++) {
            zeros += bytes[index] == 0;
        }
        w16_dec("zeros", zeros);
        UnlockResource(loaded);
        FreeResource(loaded);
    }
    file = AccessResource(instance, found);
    w16_dec("read", _lread(file, read, 64));
    w16_dec("last", read[43]);
    _lclose(file);
    w16_flush();
}

int w16_main(void)
{
    resource(1);
    resource(2);
    resource(3);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 31;
}
