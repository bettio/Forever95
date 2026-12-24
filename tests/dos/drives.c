/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DRIVES: how a program finds the drives there are, as one does that lists
 * them in a box of its own: for A: to F:, whether 0Eh and 19h can make it the
 * current one, 4408h (does it keep its disk?) and 4409h (its device's
 * attributes).
 */
#include "kit.h"

const char dos_name[] = "DRIVES";

int dos_main(void)
{
    DosRegs regs;
    char tag[2];
    WORD drive;
    WORD start;

    dos_regs(&regs, 0x1900);
    dos_int(0x21, &regs);
    start = (WORD) (regs.ax & 0xFF);
    tag[1] = '\0';
    for (drive = 0; drive < 6; drive++) {
        tag[0] = (char) ('A' + drive);
        dos_line(tag);
        dos_regs(&regs, 0x0E00);
        regs.dx = drive;
        dos_int(0x21, &regs);
        dos_regs(&regs, 0x1900);
        dos_int(0x21, &regs);
        dos_dec("current", (regs.ax & 0xFF) == drive);
        dos_regs(&regs, 0x0E00);
        regs.dx = start;
        dos_int(0x21, &regs);
        dos_regs(&regs, 0x4408);
        regs.bx = (WORD) (drive + 1);
        dos_int(0x21, &regs);
        dos_dec("4408_cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", regs.ax, 4);
        dos_regs(&regs, 0x4409);
        regs.bx = (WORD) (drive + 1);
        dos_int(0x21, &regs);
        dos_dec("4409_cf", (regs.flags & DOS_CARRY) != 0);
        dos_hex("ax", regs.ax, 4);
        dos_hex("dx", regs.dx, 4);
        dos_flush();
    }
    dos_end(0);

    return 0;
}
