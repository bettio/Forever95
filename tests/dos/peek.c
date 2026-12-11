/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * PEEK.EXE: keys read as Windows 95's EDIT reads them (ADR-309's amendment):
 * the BIOS's buffer watched through its pointers at 40:1A and 40:1C, and
 * INT 16h 10h called only once a key is there. Three keys, each awaited
 * five seconds at most by the data area's tick count.
 */
#include "kit.h"

const char dos_name[] = "PEEK";

#define BUFFER_HEAD 0x1A
#define BUFFER_TAIL 0x1C
#define TICKS 0x6C
#define FIVE_SECONDS 91

int dos_main(void)
{
    int key;

    for (key = 0; key < 3; key++) {
        WORD start = dos_peekw(0x40, TICKS);
        DosRegs regs;

        while (dos_peekw(0x40, BUFFER_HEAD) == dos_peekw(0x40, BUFFER_TAIL) &&
               (WORD) (dos_peekw(0x40, TICKS) - start) < FIVE_SECONDS) {
        }
        dos_line("key");
        if (dos_peekw(0x40, BUFFER_HEAD) == dos_peekw(0x40, BUFFER_TAIL)) {
            dos_text("got", "none");
            dos_flush();
            continue;
        }
        dos_regs(&regs, 0x1000);
        dos_int(0x16, &regs);
        dos_hex("ax", regs.ax, 4);
        dos_flush();
    }
    dos_end(0);

    return 0;
}
