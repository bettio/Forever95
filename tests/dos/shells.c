/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SHELLS: the calls COMMAND.COM makes that Windows 95's box refused or let
 * through unanswered (D2's C1.11), each with registers it can tell apart: INT
 * 2Fh's back as they went, 5D08h and 5D09h refused with 1; VERIFY's flag,
 * 2Eh's and 54h's; the HMA's room, 4A01h's and 4A02h's, which this box has
 * none of; where 52h's list leads a command interpreter to keep its batch
 * file's place, a block of DOS's own, below the first arena header; and the
 * disk reset COMMAND.COM asks for (0Dh) and the colour CLS sets (INT 10h 0Bh),
 * both answered with nothing changed (PROVISIONAL).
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
    dos_line(vector == 0x2F ? "2F" : vector == 0x10 ? "10" : "21");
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

/*
 * 52h's list followed as a command interpreter may follow it at its start: the
 * far pointer at 12h, the word at 13h there, the word at 4 there, and the far
 * pointer 20h further on, where it writes the batch file's time and place.
 */
static void batch_chain(void)
{
    DosRegs regs;
    WORD segment;
    WORD at;
    WORD first;
    unsigned long place;

    dos_regs(&regs, 0x5200);
    dos_int(0x21, &regs);
    segment = regs.es;
    first = dos_peekw(segment, (WORD) (regs.bx - 2));
    at = dos_peekw(segment, (WORD) (regs.bx + 0x12));
    segment = dos_peekw(regs.es, (WORD) (regs.bx + 0x14));
    at = dos_peekw(segment, (WORD) (at + 0x13));
    at = dos_peekw(segment, (WORD) (at + 4));
    at = (WORD) (at + 0x20);
    place = ((unsigned long) dos_peekw(segment, (WORD) (at + 2)) << 4) + dos_peekw(segment, at);
    dos_line("batch_chain");
    dos_hex("segment", dos_peekw(segment, (WORD) (at + 2)), 4);
    dos_hex("offset", dos_peekw(segment, at), 4);
    dos_dec("dos_own", place >= 0x500UL && place + 16UL <= ((unsigned long) first << 4));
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
    batch_chain();
    through(0x21, 0x5D08);
    through(0x21, 0x5D09);
    through(0x21, 0x0D00);
    through(0x10, 0x0B00);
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
