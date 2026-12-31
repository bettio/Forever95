/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * SETCLOCK.EXE: DOS's date and time set, with 2Bh and 2Dh, and what the
 * BIOS's ticks say then, by INT 1Ah, and its clock chip; a date and a time
 * there are not; and the ticks set, after which the chip is not asked, for on
 * Windows 95 it keeps the time DOS set last. The count at 0040:006C is INT
 * 1Ah's: at rest, after a while with the interrupts off, and once a tick has
 * followed a time or a count that was set.
 */
#include "kit.h"

const char dos_name[] = "SETCLOCK";

/* A count within this many ticks is the time meant: eleven seconds. */
#define NEAR_TICKS 200L

static WORD call(WORD ax, WORD cx, WORD dx, DosRegs *regs)
{
    dos_regs(regs, ax);
    regs->cx = cx;
    regs->dx = dx;
    dos_int(0x21, regs);

    return regs->ax;
}

/* 65543 ticks an hour, 1092 a minute, 18 a second and a little more. */
static DWORD ticks_of(WORD hour, WORD minute, WORD second)
{
    return ((DWORD) hour << 16) + (WORD) (hour * 7U) + (WORD) (minute * 1092U) +
           (WORD) (minute * 2U / 5U) + (WORD) (second * 18U) + second / 5U;
}

static int near_to(DWORD count, DWORD other)
{
    long off = (long) (count - other);

    return off >= -NEAR_TICKS && off <= NEAR_TICKS;
}

/* INT 1Ah's count. */
static DWORD bios_ticks(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0000);
    dos_int(0x1A, &regs);

    return ((DWORD) regs.cx << 16) | regs.dx;
}

/* The same work a turn, for @p most turns or for @p ticks of the data area's count. */
static DWORD turns(DWORD most, WORD ticks)
{
    DWORD start = dos_ticks();
    DWORD count = 0;

    for (;;) {
        DWORD gone = dos_ticks() - start;

        count++;
        if (count >= most || (ticks != 0 && gone >= ticks)) {
            return count;
        }
    }
}

/* Whether the two counts differed in a look, once a tick is past and for three more. */
static void together(const char *tag)
{
    DWORD start = bios_ticks();
    int apart = 0;

    while (bios_ticks() == start) {
    }
    while (bios_ticks() - start < 4) {
        DWORD before = dos_ticks();
        DWORD count = bios_ticks();

        if (dos_ticks() == before && count != before) {
            apart = 1;
        }
    }
    dos_line(tag);
    dos_dec("apart", apart);
    dos_flush();
}

/* What each clock says, held to @p hour, @p minute and half a minute; the chip where @p chip. */
static void clocks(const char *tag, WORD hour, WORD minute, int chip)
{
    DWORD meant = ticks_of(hour, minute, 30);
    DosRegs regs;

    dos_line(tag);
    (void) call(0x2A00, 0, 0, &regs);
    dos_dec("year", (long) regs.cx);
    dos_hex("day", regs.dx, 4);
    (void) call(0x2C00, 0, 0, &regs);
    dos_dec("dos", near_to(ticks_of(regs.cx >> 8, regs.cx & 0xFFU, regs.dx >> 8), meant));
    dos_dec("bios", near_to(bios_ticks(), meant));
    if (chip) {
        dos_regs(&regs, 0x0200);
        dos_int(0x1A, &regs);
        dos_hex("chip", regs.cx, 4);
    }
    dos_flush();
}

static void set(const char *tag, WORD ax, WORD cx, WORD dx)
{
    DosRegs regs;

    dos_line(tag);
    dos_hex("ax", call(ax, cx, dx, &regs), 4);
    dos_dec("carry", regs.flags & DOS_CARRY);
    dos_flush();
}

int dos_main(void)
{
    DosRegs regs;
    DosRegs date;
    DosRegs time;
    DWORD count = ticks_of(11, 40, 30);
    DWORD four_ticks = turns(0xFFFFFFFFUL, 4);

    together("rest");
    dos_cli();
    (void) turns(four_ticks, 0);
    dos_sti();
    together("off");
    (void) call(0x2A00, 0, 0, &date);
    (void) call(0x2C00, 0, 0, &time);
    set("date", 0x2B55, 1999, 0x0304);
    set("time", 0x2D55, 0x0A14, 0x1E00);
    clocks("set", 10, 20, 1);
    together("timed");
    set("nodate", 0x2B55, 1999, 0x021D);
    set("notime", 0x2D55, 0x1800, 0x0000);
    clocks("kept", 10, 20, 1);
    dos_regs(&regs, 0x0100);
    regs.cx = (WORD) (count >> 16);
    regs.dx = (WORD) count;
    dos_int(0x1A, &regs);
    clocks("ticked", 11, 40, 0);
    together("counted");
    set("back", 0x2B00, date.cx, date.dx);
    set("again", 0x2D00, time.cx, time.dx);
    dos_end(0);

    return 0;
}
