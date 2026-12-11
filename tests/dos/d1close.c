/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1CLOSE.EXE: a close-aware DOS program. It enables the close command with
 * INT 2Fh 168Fh (DH=0, DL=1), then asks every tenth of a second whether a
 * close was chosen (DH=1); when one was, it acknowledges it (DH=2) and ends
 * with 42h. Ends with 9 after a minute with none.
 */
#include "kit.h"

const char dos_name[] = "D1CLOSE";

int dos_main(void)
{
    DosRegs regs;
    DWORD start;
    WORD asks = 0;

    dos_regs(&regs, 0x168F);
    regs.dx = 0x0001;
    dos_int(0x2F, &regs);
    dos_show("168f_enable", &regs);
    start = dos_ticks();
    while (dos_ticks() - start < 1092) {
        DWORD wait = dos_ticks();

        dos_regs(&regs, 0x168F);
        regs.dx = 0x0100;
        dos_int(0x2F, &regs);
        asks++;
        if (regs.ax == 0) {
            dos_show("168f_query_chosen", &regs);
            dos_line("168f_asks");
            dos_dec("asks", asks);
            dos_flush();
            dos_regs(&regs, 0x168F);
            regs.dx = 0x0200;
            dos_int(0x2F, &regs);
            dos_show("168f_ack", &regs);
            dos_end(0);
            return 0x42;
        }
        while (dos_ticks() - wait < 2) {
            dos_regs(&regs, 0x1680);
            dos_int(0x2F, &regs);
        }
    }
    dos_show("168f_query_last", &regs);
    dos_end(1);

    return 9;
}
