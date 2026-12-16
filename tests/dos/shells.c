/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELLS: the calls COMMAND.COM makes that Windows 95's box refused or let
 * through unanswered (D2's C1.11), each with registers it can tell apart:
 * INT 2Fh's back as they went, 5D08h and 5D09h refused with 1; VERIFY's
 * flag, 2Eh's and 54h's; and the HMA's room, 4A01h's and 4A02h's, which
 * this box has none of.
 */
#include "kit.h"

const char dos_name[] = "SHELLS";

static void through(BYTE vector, WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = 0x1234;
    regs.cx = 0x5678;
    regs.dx = 0x9ABC;
    dos_int(vector, &regs);
    dos_line(vector == 0x2F ? "2F" : "21");
    dos_hex("call", ax, 4);
    dos_hex("ax", regs.ax, 4);
    dos_dec("unchanged", regs.bx == 0x1234 && regs.cx == 0x5678 && regs.dx == 0x9ABC);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
}

/* 4A01h or 4A02h asked for a kilobyte: BX and ES:DI as they come back. */
static void hma(WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    regs.bx = 0x0400;
    regs.di = 0x5678;
    dos_int(0x2F, &regs);
    dos_line("hma");
    dos_hex("call", ax, 4);
    dos_hex("bx", regs.bx, 4);
    dos_hex("es", regs.es == dos_ds() ? 0 : regs.es, 4);
    dos_hex("di", regs.di, 4);
    dos_flush();
}

static WORD verify(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x5400);
    dos_int(0x21, &regs);

    return regs.ax & 0xFFU;
}

int dos_main(void)
{
    static const WORD multiplex[] = {0x4810, 0xAE00, 0xAE01, 0x1902, 0x5500,
                                     0xB700, 0xB707, 0xB711, 0x1611, 0x4A04};
    DosRegs regs;
    int i;

    for (i = 0; i < (int) (sizeof(multiplex) / sizeof(multiplex[0])); i++) {
        through(0x2F, multiplex[i]);
    }
    hma(0x4A01);
    hma(0x4A02);
    through(0x21, 0x5D08);
    through(0x21, 0x5D09);
    dos_line("verify");
    dos_hex("start", verify(), 2);
    dos_regs(&regs, 0x2E01);
    dos_int(0x21, &regs);
    dos_hex("on", verify(), 2);
    dos_regs(&regs, 0x2E00);
    dos_int(0x21, &regs);
    dos_hex("off", verify(), 2);
    dos_flush();
    dos_end(0);

    return 0;
}
