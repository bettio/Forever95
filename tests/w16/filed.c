/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A program that imports from a library by its file's name, W16OTHER, while
 * the library calls itself W16REAL: linkers wrote either.
 */
#include "kit.h"

const char w16_name[] = "W16FILED";

DWORD FAR PASCAL W16Add(WORD a, WORD b);

int w16_main(void)
{
    HINSTANCE loaded;

    w16_line("import");
    w16_hex("sum", W16Add(40, 2), 8);
    w16_dec("real", GetModuleHandle("W16REAL") != NULL);
    w16_dec("other", GetModuleHandle("W16OTHER") != NULL);
    w16_dec("used", GetModuleUsage(GetModuleHandle("W16REAL")));
    w16_flush();
    loaded = LoadLibrary("W16OTHER.DLL");
    w16_line("loaded");
    w16_dec("used", GetModuleUsage(loaded));
    w16_flush();
    FreeLibrary(loaded);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
