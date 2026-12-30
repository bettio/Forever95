/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A library with no data segment, W16NODAT: its exports keep the opening they
 * were written with, so they run on their caller's; and what its instance is.
 */
#include "kit.h"

const char w16_name[] = "W16NODGR";

static void export(const char *name, HINSTANCE library)
{
    WORD(FAR PASCAL * proc)(void) = (WORD(FAR PASCAL *)(void)) GetProcAddress(library, name);
    const BYTE FAR *bytes = (const BYTE FAR *) proc;

    w16_line("export");
    w16_text("name", name);
    w16_dec("found", proc != NULL);
    if (proc != NULL) {
        w16_hex("b", bytes[0], 2);
        w16_hex("b", bytes[1], 2);
        w16_hex("b", bytes[2], 2);
        w16_dec("ours", proc() == w16_ds());
    }
    w16_flush();
}

int w16_main(void)
{
    HINSTANCE library = LoadLibrary("W16NODAT.DLL");

    w16_line("library");
    w16_dec("loaded", (WORD) library >= 32);
    w16_dec("module", (HMODULE) library == GetModuleHandle("W16NODAT"));
    w16_flush();
    export("W16DATA", library);
    export("W16DATA2", library);
    FreeLibrary(library);
    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
