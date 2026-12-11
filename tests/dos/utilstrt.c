/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * UTILSTRT.EXE: what Windows 95's MORE and CHOICE ask at their start beside
 * their files (D1SPY; ADR-311's amendment): INT 2Fh 122Eh with DH=2Ah four
 * times, each call made with the AX the last one left, as MORE's do, then
 * with DL=08h and a pointer of its own in ES:DI; and 440Ch, which Windows
 * 95's box refused MORE.
 */
#include "kit.h"

const char dos_name[] = "UTILSTRT";

static void show(const char *tag, const DosRegs *regs)
{
    dos_line(tag);
    dos_hex("ax", regs->ax, 4);
    if (regs->es == dos_ds()) {
        dos_text("es", "ds");
    } else {
        dos_hex("es", regs->es, 4);
    }
    dos_hex("di", regs->di, 4);
    dos_dec("zf", (regs->flags & DOS_ZERO) != 0);
    dos_flush();
}

int dos_main(void)
{
    static const WORD tables[4] = {0x2A00, 0x2A06, 0x2A02, 0x2A04};
    DosRegs regs;
    int i;

    dos_regs(&regs, 0x122E);
    for (i = 0; i < 4; i++) {
        regs.bx = 0x2A2D;
        regs.cx = 0;
        regs.dx = tables[i];
        regs.es = 0;
        regs.di = 0;
        dos_int(0x2F, &regs);
        show(i == 0 ? "122e_tables" : "122e_again", &regs);
    }
    dos_regs(&regs, 0x122E);
    regs.bx = 0x0006;
    regs.cx = 0x0200;
    regs.dx = 0x0C08;
    regs.es = dos_ds();
    regs.di = 0x1234;
    dos_int(0x2F, &regs);
    show("122e_retriever", &regs);
    dos_regs(&regs, 0x440C);
    regs.bx = 0x0002;
    regs.cx = 0x037F;
    dos_int(0x21, &regs);
    dos_line("440c");
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_flush();
    dos_end(0);

    return 0;
}
