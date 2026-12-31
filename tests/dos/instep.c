/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * INSTEP.EXE: the timer's count beside its interrupts (ADR-372). A program
 * that wants a finer time than its interrupts give makes it of the two, so
 * many of them and so much of the count gone, and looks again when one came
 * in between. Then the count is never found started again without its
 * interrupt; the time never goes back, though the program looks only now and
 * then; and it moves as the program looks, not in leaps. Nor does it go back
 * where a tick falls due while the program uses ports with the interrupts off,
 * and counts that tick only with the next one.
 */
#include "kit.h"

const char dos_name[] = "INSTEP";

/* 200 interrupts a second. */
#define DIVISOR 5966U
#define TIMER_COUNT 0x40U
#define TIMER_MODE 0x43U
/* Channel 0, its low byte and its high one, mode 2: from the divisor down to 1. */
#define MODE_RATE 0x34U
#define MODE_BIOS 0x36U
#define WATCHED_TICKS 100U
#define SELDOM_TICKS 60U
#define LOCKED_ROUNDS 30U
/* What the ports of a round take of the count, half of it where they go fast, begun with less left. */
#define DRIVER_COUNTS 2000U
#define LEFT_MOST 600U
#define LEFT_LEAST 100U
/* Any port will do. */
#define SPEAKER_PORT 0x61U
/* Of so many looks, those that find more than a period gone: the host at something else. */
#define LEAPS_MOST 10U

DWORD times(WORD first, WORD second);
#pragma aux times = "mul dx" parm[ax][dx] value[dx ax];

static WORD full;
static WORD zero;
static WORD back;
static WORD leaps;
static DWORD last;
/* The ticks not counted yet, as long as the interrupts are so many. */
static WORD owed;
static WORD owed_at;

static void set_timer(BYTE mode, WORD divisor)
{
    dos_cli();
    dos_out(TIMER_MODE, mode);
    dos_out(TIMER_COUNT, (BYTE) divisor);
    dos_out(TIMER_COUNT, (BYTE) (divisor >> 8));
    dos_counts[DOS_COUNT_08] = 0;
    dos_sti();
}

static WORD count_now(void)
{
    BYTE low;

    dos_out(TIMER_MODE, 0);
    low = dos_in(TIMER_COUNT);

    return low | ((WORD) dos_in(TIMER_COUNT) << 8);
}

/* The interrupts as this program has counted them. */
static WORD ticks_now(void)
{
    WORD came = dos_counts[DOS_COUNT_08];

    return came == owed_at ? came - owed : came;
}

/* The time in the timer's counts since it was set, and what is wrong with it noted. */
static void look(void)
{
    WORD ticks;
    WORD count;
    DWORD now;

    do {
        ticks = ticks_now();
        count = count_now();
    } while (ticks != ticks_now());
    now = times(ticks, DIVISOR) + DIVISOR - count;
    full += count >= DIVISOR;
    zero += count == 0;
    back += now < last;
    leaps += now > last + DIVISOR;
    last = now;
}

static void use_ports(WORD times_over)
{
    while (times_over-- != 0) {
        (void) dos_in(SPEAKER_PORT);
    }
}

/* How often a round has to use a port to take so much of the count. */
static WORD driver_length(void)
{
    WORD before;
    WORD after;

    do {
        before = count_now();
        use_ports(16);
        after = count_now();
    } while (after >= before);

    return DRIVER_COUNTS / ((before - after) / 16U + 1U) + 1U;
}

/* A round of ports with the interrupts off, a tick due meanwhile: whether one was. */
static BYTE drive_locked(WORD length)
{
    WORD came;
    WORD left;

    /* The tick that makes up for the round before. */
    while (dos_counts[DOS_COUNT_08] == owed_at) {
    }
    do {
        left = count_now();
    } while (left > LEFT_MOST || left < LEFT_LEAST);
    look();
    came = dos_counts[DOS_COUNT_08];
    dos_cli();
    use_ports(length);
    dos_sti();
    use_ports(1);
    owed_at = dos_counts[DOS_COUNT_08];
    owed = owed_at - came;
    look();

    return count_now() > left;
}

static void show(const char *tag)
{
    dos_line(tag);
    dos_dec("full", full);
    dos_dec("zero", zero);
    dos_dec("back", back);
}

int dos_main(void)
{
    (void) dos_hook(0x08, DOS_HANDLER(dos_h08));
    set_timer(MODE_RATE, DIVISOR);
    while (dos_counts[DOS_COUNT_08] < WATCHED_TICKS) {
        look();
    }
    show("often");
    dos_dec("even", leaps <= LEAPS_MOST);
    dos_flush();

    /* The program does something else for some interrupts, then looks. */
    while (dos_counts[DOS_COUNT_08] < WATCHED_TICKS + SELDOM_TICKS) {
        WORD until = dos_counts[DOS_COUNT_08] + 3U;

        while (dos_counts[DOS_COUNT_08] < until) {
        }
        look();
    }
    show("seldom");
    dos_flush();

    {
        WORD length = driver_length();
        WORD due = 0;
        WORD round;

        for (round = 0; round < LOCKED_ROUNDS; round++) {
            due += drive_locked(length);
        }
        show("locked");
        dos_dec("mostly_due", due > LOCKED_ROUNDS / 2U);
        dos_flush();
    }

    set_timer(MODE_BIOS, 0);
    dos_end(0);

    return 0;
}
