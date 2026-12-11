/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* D1HELO: the kit itself, its entry registers and its 4Ah, and a line on handle 1's path. */
#include "kit.h"

const char dos_name[] = "D1HELO";

int dos_main(void)
{
    static const char *names[13] = {"ax", "bx", "cx", "dx", "si", "di", "bp",
                                    "sp", "ds", "es", "ss", "cs", "fl"};
    int i;

    dos_line("entry");
    for (i = 0; i < 13; i++) {
        dos_hex(names[i], dos_entry[i], 4);
    }
    dos_flush();
    dos_line("shrink");
    dos_hex("ax", dos_shrink[0], 4);
    dos_hex("bx", dos_shrink[1], 4);
    dos_dec("cf", dos_shrink[2]);
    dos_flush();
    dos_line("hello");
    dos_text("text", "Hello from the kit");
    dos_flush();
    dos_end(0);

    return 0;
}
