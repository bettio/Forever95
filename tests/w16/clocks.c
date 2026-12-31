/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The PC's clocks as a Windows program sets and reads them: DOS's date and
 * time (INT 21h 2Ah to 2Dh), the BIOS's ticks and its clock chip (INT 1Ah).
 * What the chip says is asked where DOS set the time last: on Windows 95 it
 * has a time of its own once the ticks or the chip itself were set.
 */
#include "kit.h"

const char w16_name[] = "W16CLOCK";

static void bios_time(WORD ax, WORD cx, WORD dx, W16Regs *out);
#pragma aux bios_time =                                                                            \
    "int 1Ah"                                                                                      \
    "mov word ptr [si], ax"                                                                        \
    "mov word ptr [si+4], cx"                                                                      \
    "mov word ptr [si+6], dx"                                                                      \
    "sbb ax, ax"                                                                                   \
    "mov word ptr [si+16], ax" parm[ax][cx][dx][si] modify[ax bx cx dx];

static void dos_call(W16Regs *r, WORD ax, WORD dx)
{
    r->ax = ax;
    r->bx = 0;
    r->cx = 0;
    r->dx = dx;
    r->si = r->di = 0;
    r->ds = r->es = w16_ds();
    w16_dos(r, W16_INT21);
}

/* Without a long's multiplication, which the kit has no routine for. */
static long seconds_of(WORD hour, WORD minute, WORD second)
{
    long minutes = hour * 60 + minute;

    return (minutes << 6) - (minutes << 2) + second;
}

/* 65536 ticks an hour: 1092.27 a minute, 18.2 a second. */
static long ticks_of(WORD hour, WORD minute, WORD second)
{
    return ((long) hour << 16) + (long) (minute * 1092U) + minute * 27U / 100U + second * 18U +
           second / 5U;
}

static long dos_seconds(void)
{
    W16Regs r;

    dos_call(&r, 0x2C00, 0);

    return seconds_of(r.cx >> 8, r.cx & 0xFF, r.dx >> 8);
}

static int from_bcd(WORD value)
{
    return (int) ((value >> 4) & 15) * 10 + (int) (value & 15);
}

static long ticks(void)
{
    W16Regs r;

    bios_time(0x0000, 0, 0, &r);

    return ((long) r.cx << 16) | r.dx;
}

static BOOL near_to(long one, long other, long by)
{
    long off = one - other;

    return off >= -by && off <= by;
}

/* DOS's date or time set: AL's answer. */
static void set(const char *tag, WORD ax, WORD cx, WORD dx)
{
    W16Regs r;

    r.ax = ax;
    r.bx = r.si = r.di = 0;
    r.cx = cx;
    r.dx = dx;
    r.ds = r.es = w16_ds();
    w16_dos(&r, W16_INT21);
    w16_line(tag);
    w16_hex("ax", r.ax, 4);
    w16_dec("carry", r.flags & 1);
    w16_flush();
}

/* What the clocks say now: DOS's date and time, the BIOS's ticks and, with @p chip, its chip. */
static void clocks(const char *tag, WORD hour, WORD minute, BOOL chip)
{
    W16Regs r;
    long seconds = seconds_of(hour, minute, 30);

    w16_line(tag);
    dos_call(&r, 0x2A00, 0);
    w16_dec("year", r.cx);
    w16_hex("day", r.dx, 4);
    w16_dec("weekday", r.ax & 0xFF);
    w16_dec("dos", near_to(dos_seconds(), seconds, 9));
    w16_dec("ticks", near_to(ticks(), ticks_of(hour, minute, 30), 200));
    if (chip) {
        bios_time(0x0400, 0, 0, &r);
        w16_hex("chip", ((DWORD) r.cx << 16) | r.dx, 8);
        w16_hex("ah", r.ax >> 8, 2);
        w16_dec("carry", r.flags != 0);
        bios_time(0x0200, 0, 0, &r);
        w16_dec("near", near_to(seconds_of(from_bcd(r.cx >> 8), from_bcd(r.cx & 0xFF),
                                           from_bcd(r.dx >> 8)), seconds, 9));
        w16_dec("summer", r.dx & 0xFF);
        w16_hex("ah", r.ax >> 8, 2);
        w16_dec("carry", r.flags != 0);
    }
    w16_flush();
}

static void bios_set(const char *tag, WORD ax, WORD cx, WORD dx)
{
    W16Regs r;

    bios_time(ax, cx, dx, &r);
    w16_line(tag);
    w16_hex("ah", r.ax >> 8, 2);
    w16_dec("carry", r.flags != 0);
    w16_flush();
}

int w16_main(void)
{
    W16Regs r, date, time;
    DWORD began;
    long count;

    dos_call(&date, 0x2A00, 0);
    dos_call(&time, 0x2C00, 0);

    set("date", 0x2B55, 1999, 0x0304);
    set("time", 0x2D55, 0x0A14, 0x1E00);
    clocks("set", 10, 20, TRUE);
    set("nodate", 0x2B55, 1999, 0x021D);
    set("noyear", 0x2B55, 1979, 0x0304);
    set("late", 0x2B55, 2100, 0x0304);
    set("notime", 0x2D55, 0x1800, 0x0000);
    clocks("kept", 10, 20, TRUE);

    /* The count of 11:40:30, and a day's last one. */
    count = ticks_of(11, 40, 30);
    bios_set("ticks", 0x0100, (WORD) (count >> 16), (WORD) count);
    clocks("ticked", 11, 40, FALSE);
    bios_set("chiptime", 0x0300, 0x1450, 0x3000);
    clocks("chipped", 11, 40, FALSE);
    bios_set("chipdate", 0x0500, 0x2001, 0x0607);
    clocks("dated", 11, 40, FALSE);

    began = GetTickCount();
    count = ticks();
    while (GetTickCount() - began < 500) {
    }
    bios_time(0x00AA, 0, 0, &r);
    w16_line("moves");
    w16_dec("on", ticks() > count + 5 && ticks() < count + 40);
    w16_dec("al", r.ax & 0xFF);
    w16_flush();

    /* As it was, a moment later. */
    set("back", 0x2B00, date.cx, date.dx);
    set("again", 0x2D00, time.cx, time.dx);

    w16_line("end");
    w16_dec("done", 1);
    w16_flush();

    return 0;
}
