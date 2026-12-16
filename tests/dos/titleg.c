/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* TITLEG: TITLEC's child, which waits for C:\GO0.TXT and ends, writing nothing. */
#include "kit.h"

const char dos_name[] = "TITLEG";

int dos_main(void)
{
    DosRegs regs;

    for (;;) {
        dos_regs(&regs, 0x4300);
        regs.dx = (WORD) "C:\\GO0.TXT";
        dos_int(0x21, &regs);
        if ((regs.flags & DOS_CARRY) == 0) {
            break;
        }
        dos_regs(&regs, 0x1680);
        dos_int(0x2F, &regs);
    }
    dos_regs(&regs, 0x4C00);
    dos_int(0x21, &regs);

    return 0;
}
