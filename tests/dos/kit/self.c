/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* A test program that starts itself again, for what one leaves to the next (kit.h). */
#include "kit.h"

BYTE dos_run_self(char letter)
{
    static char path[80];
    static char tail[] = "\003 /?\r";
    static WORD block[7];
    DosRegs regs;
    WORD at = 0;
    WORD i;
    WORD environment = dos_peekw(dos_entry[9], 0x2C);

    /* Past the environment's end and the count after it, the program's own path. */
    while (dos_peekw(environment, at) != 0) {
        at++;
    }
    at += 4;
    for (i = 0; i < sizeof(path) - 1; i++) {
        path[i] = dos_peek(environment, at + i);
    }
    tail[3] = letter;
    block[1] = (WORD) tail;
    block[2] = dos_ds();
    block[3] = 0x5C;
    block[4] = dos_entry[9];
    block[5] = 0x6C;
    block[6] = dos_entry[9];
    dos_regs(&regs, 0x4B00);
    regs.dx = (WORD) path;
    regs.bx = (WORD) block;
    dos_int(0x21, &regs);
    if ((regs.flags & DOS_CARRY) != 0) {
        return 0xFF;
    }
    dos_regs(&regs, 0x4D00);
    dos_int(0x21, &regs);

    return (BYTE) regs.ax;
}
