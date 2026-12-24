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
 * then; and it moves as the program looks, not in leaps.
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
/* Of so many looks, those that find more than a period gone: the host at something else. */
#define LEAPS_MOST 10U

DWORD times(WORD first, WORD second);
#pragma aux times = "mul dx" parm[ax][dx] value[dx ax];

static WORD full;
static WORD zero;
static WORD back;
static WORD leaps;
static DWORD last;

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

/* The time in the timer's counts since it was set, and what is wrong with it noted. */
static void look(void)
{
    WORD ticks;
    WORD count;
    DWORD now;

    do {
        ticks = dos_counts[DOS_COUNT_08];
        count = count_now();
    } while (ticks != dos_counts[DOS_COUNT_08]);
    now = times(ticks, DIVISOR) + DIVISOR - count;
    full += count >= DIVISOR;
    zero += count == 0;
    back += now < last;
    leaps += now > last + DIVISOR;
    last = now;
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

    set_timer(MODE_BIOS, 0);
    dos_end(0);

    return 0;
}
