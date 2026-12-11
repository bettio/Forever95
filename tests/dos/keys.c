/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * KEYS.EXE: the keys a DOS program reads (ADR-309). It hooks INT 9, INT 15h
 * and INT 1Bh as D1KEY did, each hook counting and chaining, says so at once
 * through DOS, for whoever types, then reads keys
 * with INT 16h 10h until Esc and with 00h until Esc again, a line a key, each
 * read waiting for its key as a program's does; last, whether every byte the
 * keys made went through both its INT 9 and its INT 15h hooks: the 45 up to
 * the last Esc's press, and its release's if that has come by then.
 */
#include "kit.h"

const char dos_name[] = "KEYS";

#define ESC 0x011BU
#define BYTES_TO_LAST_PRESS 45U

/* Written now, not held as the kit's lines are until the end. */
static void say_ready(void)
{
    static const char ready[] = "KEYS:ready\r\n";
    DosRegs regs;

    dos_regs(&regs, 0x4000);
    regs.bx = 1;
    regs.cx = sizeof(ready) - 1;
    regs.dx = (WORD) ready;
    dos_int(0x21, &regs);
}

/* Keys read through @p function until Esc, each on a line tagged @p tag. */
static void read_keys(const char *tag, BYTE function)
{
    DosRegs regs;

    do {
        dos_regs(&regs, (WORD) (function << 8));
        dos_int(0x16, &regs);
        dos_line(tag);
        dos_hex("ax", regs.ax, 4);
        dos_flush();
    } while (regs.ax != ESC);
}

int dos_main(void)
{
    dos_hook(0x09, DOS_HANDLER(dos_h09));
    dos_hook(0x15, DOS_HANDLER(dos_h15));
    dos_hook(0x1B, DOS_HANDLER(dos_h1b));
    say_ready();
    read_keys("enhanced", 0x10);
    read_keys("old", 0x00);
    dos_line("hooks");
    dos_dec("int9_is_int15", dos_counts[DOS_COUNT_09] == dos_counts[DOS_COUNT_15]);
    dos_dec("every_byte", dos_counts[DOS_COUNT_09] == BYTES_TO_LAST_PRESS ||
                              dos_counts[DOS_COUNT_09] == BYTES_TO_LAST_PRESS + 1U);
    dos_dec("int1b", dos_counts[DOS_COUNT_1B]);
    dos_hex("flags", dos_peek(0x40, 0x17), 2);
    dos_flush();
    dos_end(0);

    return 9;
}
