/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * TITLEC: TITLEP's child, which runs TITLEG, then waits for C:\GO1.TXT and
 * ends, writing nothing.
 */
#include "kit.h"

const char dos_name[] = "TITLEC";

static const char child[] = "C:\\DOS\\TITLEG.EXE";
static char tail[2] = {0, '\r'};
static BYTE fcb[16] = {0, ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' ', ' '};
static WORD block[7];

int dos_main(void)
{
    DosRegs regs;

    block[0] = 0;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = (WORD) fcb;
    block[4] = dos_ds();
    block[5] = (WORD) fcb;
    block[6] = dos_ds();
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) child;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    for (;;) {
        dos_regs(&regs, 0x4300);
        regs.dx = (WORD) "C:\\GO1.TXT";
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
