/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A library whose entry calls an entry the host has not built: the task
 * ends inside LoadLibrary, at that entry, as it would at the top, and the
 * line after LoadLibrary never comes.
 */
#include "kit.h"

const char w16_name[] = "W16NEST";

int w16_main(void)
{
    HINSTANCE h;

    w16_line("before");
    w16_flush();
    h = LoadLibrary("W16NESTL.DLL");
    w16_line("after");
    w16_dec("h", (long) h);
    w16_flush();
    return 16;
}
