/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D1TMR: the timer a DOS box gives. INT 8 and 1Ch counted against the BIOS
 * count and DOS's clock over 91 ticks; the PIT's counter latched and read 64
 * times; channel 0 set to a divisor of 4000h and INT 8 counted over five of
 * the real-time clock's seconds, then put back and counted again. Rates are
 * shown as how they relate (INT 8 against the BIOS count, the count against
 * the clock), within what a slice of a second's timing allows.
 */
#include "kit.h"

const char dos_name[] = "D1TMR";

#define STANDING 3000000UL
/* A second the RTC has not moved in for this many ticks, two seconds' worth: it stands. */
#define STANDING_TICKS 37UL

void halt(void);
#pragma aux halt = "hlt";

/* The DOS clock (2Ch) as hundredths within its minute: 16-bit sums, no runtime helper. */
static WORD dos_centiseconds(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x2C00);
    dos_int(0x21, &regs);

    return (WORD) ((regs.dx >> 8) * 100 + (regs.dx & 0xFF));
}

/* Hundredths from @p start to now, a minute's wrap allowed. */
static WORD centiseconds_since(WORD start)
{
    WORD now = dos_centiseconds();

    return (WORD) (now >= start ? now - start : now + 6000 - start);
}

/* The real-time clock's seconds (BCD as INT 1Ah 02h answers), or 0xFFFF on error. */
static WORD rtc_seconds(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200);
    dos_int(0x1A, &regs);

    return (regs.flags & DOS_CARRY) != 0 ? 0xFFFFU : (WORD) (regs.dx >> 8);
}

/* Waits until @p ticks BIOS ticks have passed; false when the count stands. */
static int wait_ticks(DWORD ticks)
{
    DWORD start = dos_ticks();
    DWORD loops = 0;

    while (dos_ticks() - start < ticks) {
        halt();
        if (dos_ticks() == start && ++loops > STANDING) {
            return 0;
        }
    }

    return 1;
}

/* Waits for @p count changes of the RTC's seconds; false when it stands. */
static int wait_seconds(WORD count)
{
    WORD last = rtc_seconds();
    DWORD since = dos_ticks();
    DWORD loops = 0;

    while (count > 0) {
        WORD now = rtc_seconds();

        if (now != last) {
            last = now;
            count--;
            since = dos_ticks();
            loops = 0;
        } else if (dos_ticks() - since > STANDING_TICKS || ++loops > STANDING) {
            /* Two seconds' ticks with no second gone, or no tick at all: the clock stands. */
            return 0;
        }
    }

    return 1;
}

static void rate(void)
{
    WORD int8;
    WORD int1c;
    DWORD ticks;
    WORD clock;
    int ran;

    dos_hook(0x08, DOS_HANDLER(dos_h08));
    dos_hook(0x1C, DOS_HANDLER(dos_h1c));
    wait_ticks(1);
    int8 = dos_counts[DOS_COUNT_08];
    int1c = dos_counts[DOS_COUNT_1C];
    ticks = dos_ticks();
    clock = dos_centiseconds();
    ran = wait_ticks(91);
    {
        WORD seen = (WORD) (dos_counts[DOS_COUNT_08] - int8);
        WORD user = (WORD) (dos_counts[DOS_COUNT_1C] - int1c);
        WORD bda = (WORD) (dos_ticks() - ticks);
        WORD centiseconds = centiseconds_since(clock);

        dos_line("rate");
        dos_dec("ran", ran);
        dos_dec("bda", bda);
        dos_dec("int8_is_bda", seen + 1 >= bda && seen <= bda + 1);
        dos_dec("int1c_is_int8", user == seen);
        /* 91 ticks are 500 hundredths of a second: within a tenth. */
        dos_dec("clock_close", centiseconds >= 450 && centiseconds <= 550);
        dos_hex("midnight", dos_peek(0x40, 0x70), 2);
        dos_flush();
    }
}

/* Channel 0 latched and read: what 64 reads in a row show. */
static void latches(void)
{
    WORD first = 0;
    WORD last = 0;
    WORD low = 0xFFFF;
    WORD high = 0;
    WORD downs = 0;
    WORD ups = 0;
    WORD same = 0;
    WORD i;

    for (i = 0; i < 64; i++) {
        WORD value;

        dos_out(0x43, 0x00);
        value = dos_in(0x40);
        value = (WORD) (value | (dos_in(0x40) << 8));
        if (i == 0) {
            first = value;
        } else if (value < last) {
            downs++;
        } else if (value > last) {
            ups++;
        } else {
            same++;
        }
        last = value;
        low = value < low ? value : low;
        high = value > high ? value : high;
    }
    (void) first;
    (void) low;
    (void) high;
    dos_line("latch");
    dos_dec("downs", downs);
    dos_dec("ups", ups);
    dos_dec("same", same);
    dos_flush();
}

static void divisor(WORD value)
{
    dos_out(0x43, 0x36);
    dos_out(0x40, (BYTE) value);
    dos_out(0x40, (BYTE) (value >> 8));
}

/* INT 8's count against @p rate times the BIOS's, and the BIOS's against the seconds' 18.2 each. */
static void counted_seconds(const char *tag, WORD seconds, WORD rate)
{
    WORD int8;
    DWORD ticks;
    int ran;

    wait_seconds(1);
    int8 = dos_counts[DOS_COUNT_08];
    ticks = dos_ticks();
    ran = wait_seconds(seconds);
    {
        WORD seen = (WORD) (dos_counts[DOS_COUNT_08] - int8);
        WORD bda = (WORD) (dos_ticks() - ticks);
        /* 18.2 ticks a second, by additions: within a tenth either way. */
        WORD expected = (WORD) (seconds * 18 + seconds / 5);
        WORD slack = (WORD) (expected / 10 + 1);
        WORD wanted = 0;
        WORD i;

        for (i = 0; i < rate; i++) {
            wanted = (WORD) (wanted + bda);
        }
        dos_line(tag);
        dos_dec("ran", ran);
        dos_dec("seconds", seconds);
        dos_dec("int8_rate", seen + slack >= wanted && seen <= wanted + slack);
        dos_dec("bda_close", bda + slack >= expected && bda <= expected + slack);
        dos_flush();
    }
}

int dos_main(void)
{
    rate();
    latches();
    divisor(0x4000);
    counted_seconds("fast", 5, 4);
    divisor(0x0000);
    counted_seconds("back", 3, 1);
    dos_end(0);

    return 0;
}
