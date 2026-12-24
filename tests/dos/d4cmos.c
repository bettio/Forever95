/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D4CMOS.EXE: the clock chip and its memory at ports 70h and 71h (ADR-371):
 * how the chip runs, the time in it against DOS's, the bit that announces a
 * new second, the memory the BIOS counted, and a byte written there. The
 * byte's old value is put back, whatever chip answers.
 */
#include "kit.h"

const char dos_name[] = "D4CMOS";

#define INDEX 0x70
#define DATA 0x71
#define CHANGING 0x80
/* A byte no BIOS gives a meaning to. */
#define SPARE 0x5F
#define PATTERN 0x5A
/* Ticks in which a second is sure to end. */
#define TICKS_OF_A_SECOND 20
#define TRIES 3

DWORD times(WORD first, WORD second);
#pragma aux times = "mul dx" parm[ax][dx] value[dx ax];

static BYTE byte_at(BYTE index)
{
    dos_out(INDEX, index);

    return dos_in(DATA);
}

static WORD word_at(BYTE index)
{
    WORD low = byte_at(index);

    return low | (WORD) byte_at((BYTE) (index + 1)) << 8;
}

static WORD binary(BYTE bcd)
{
    return (WORD) ((bcd >> 4) * 10 + (bcd & 0x0F));
}

static DWORD seconds_of(WORD hours, WORD minutes, WORD seconds)
{
    return times(hours, 3600) + minutes * 60U + seconds;
}

/* DOS's time to the second in one count, and its date. */
static DWORD dos_seconds(DosRegs *date)
{
    DosRegs regs;

    dos_regs(date, 0x2A00);
    dos_int(0x21, date);
    dos_regs(&regs, 0x2C00);
    dos_int(0x21, &regs);

    return seconds_of(regs.cx >> 8, regs.cx & 0xFF, regs.dx >> 8);
}

static DWORD chip_seconds(void)
{
    return seconds_of(binary(byte_at(0x04)), binary(byte_at(0x02)), binary(byte_at(0x00)));
}

/* The chip read between two reads of DOS's: with one second in both, it has to be the chip's. */
static void compare(void)
{
    DosRegs date;
    DWORD before = 0;
    DWORD chip = 1;
    int same = 0;
    int i;

    for (i = 0; i < TRIES && !same; i++) {
        before = dos_seconds(&date);
        chip = chip_seconds();
        same = dos_seconds(&date) == before;
    }
    dos_line("time");
    dos_dec("one_second", same);
    dos_dec("apart", (long) (chip - before));
    dos_dec("year", binary(byte_at(0x32)) * 100U + binary(byte_at(0x09)) == date.cx);
    dos_dec("month", binary(byte_at(0x08)) == date.dx >> 8);
    dos_dec("day", binary(byte_at(0x07)) == (date.dx & 0xFF));
    dos_dec("weekday", byte_at(0x06) == (date.ax & 0xFF) + 1);
    dos_flush();
}

/* Polled as programs do that start at a second's beginning. */
static void announced(void)
{
    BYTE first = byte_at(0x00);
    DWORD end = dos_ticks() + TICKS_OF_A_SECOND;
    int up = 0;
    int before = 0;

    while (dos_ticks() < end && byte_at(0x00) == first) {
        up |= (byte_at(0x0A) & CHANGING) != 0;
        before = 1;
    }
    dos_line("second");
    dos_dec("waited", before);
    dos_dec("announced", up);
    dos_dec("next", byte_at(0x00) != first);
    dos_flush();
}

int dos_main(void)
{
    BYTE old;
    BYTE changed;
    WORD sum = 0;
    BYTE at;

    dos_line("chip");
    dos_hex("index", dos_in(INDEX), 2);
    dos_hex("a", byte_at(0x0A) & 0x7F, 2);
    dos_hex("b", byte_at(0x0B), 2);
    dos_hex("c", byte_at(0x0C), 2);
    dos_hex("d", byte_at(0x0D), 2);
    dos_flush();
    compare();
    announced();
    for (at = 0x10; at < 0x2E; at++) {
        sum += byte_at(at);
    }
    dos_line("memory");
    dos_dec("base", word_at(0x15));
    dos_dec("above", word_at(0x30));
    dos_dec("set", word_at(0x17));
    dos_dec("sum", sum == ((WORD) byte_at(0x2E) << 8 | byte_at(0x2F)));
    dos_flush();
    dos_line("devices");
    dos_hex("floppies", byte_at(0x10), 2);
    dos_hex("disks", byte_at(0x12), 2);
    dos_hex("equipment", byte_at(0x14), 2);
    dos_flush();
    old = byte_at(SPARE);
    dos_out(DATA, PATTERN);
    changed = byte_at(SPARE);
    dos_out(DATA, old);
    dos_line("spare");
    dos_hex("before", old, 2);
    dos_hex("written", changed, 2);
    dos_hex("after", byte_at(SPARE), 2);
    dos_flush();
    dos_end(0);

    return 0;
}
