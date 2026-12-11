/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * EDITSTRT.EXE: what Windows 95's EDIT asks at its start beside its files
 * (D1SPY; ADR-312): 65h's capitals, sorting and double-byte tables, with a
 * few of their entries, and INT 33h's two resets.
 */
#include "kit.h"

const char dos_name[] = "EDITSTRT";

static BYTE pointer[8];

/* 65h's table @p ax: the answer, its length, and the entries for @p first and @p second. */
static void table(const char *tag, WORD ax, WORD first, WORD second)
{
    DosRegs regs;
    WORD offset;
    WORD segment;

    dos_regs(&regs, ax);
    regs.bx = 0xFFFF;
    regs.dx = 0xFFFF;
    regs.cx = sizeof(pointer);
    regs.di = (WORD) pointer;
    regs.es = dos_ds();
    dos_int(0x21, &regs);
    offset = (WORD) (pointer[1] | (pointer[2] << 8));
    segment = (WORD) (pointer[3] | (pointer[4] << 8));
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_dec("cf", (regs.flags & DOS_CARRY) != 0);
    dos_hex("cx", regs.cx, 4);
    dos_hex("id", pointer[0], 2);
    dos_hex("length", dos_peekw(segment, offset), 4);
    if (first != 0xFFFF) {
        dos_hex("a", dos_peek(segment, (WORD) (offset + 2U + first)), 2);
        dos_hex("b", dos_peek(segment, (WORD) (offset + 2U + second)), 2);
    }
    dos_flush();
}

static void mouse(const char *tag, WORD ax)
{
    DosRegs regs;

    dos_regs(&regs, ax);
    dos_int(0x33, &regs);
    dos_line(tag);
    dos_hex("ax", regs.ax, 4);
    dos_flush();
}

int dos_main(void)
{
    /* The capitals of 81h (u umlaut), A4h (n tilde), 82h (e acute) and 83h; the places of 'a' and E1h (sharp s). */
    table("6502", 0x6502, 0x81 - 0x80, 0xA4 - 0x80);
    table("6504", 0x6504, 0x82 - 0x80, 0x83 - 0x80);
    table("6506", 0x6506, 0x61, 0xE1);
    table("6507", 0x6507, 0xFFFF, 0);
    mouse("33_0000", 0x0000);
    mouse("33_0021", 0x0021);
    dos_end(0);

    return 0;
}
