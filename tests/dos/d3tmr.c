/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * D3TMR: how often a DOS program's INT 8 handler really runs. The timer chip
 * is set to rates from 18 to 1000 a second, and the calls are counted over a
 * second of the real-time clock, first in real mode, then as a DPMI client,
 * the program halted meanwhile. Windows 95 gave every one of them, full
 * screen and in a window with the focus: "kept" says whether they came,
 * within a tenth.
 *
 * Then a handler that passes one call in 65536 counts to the one before it,
 * as programs with a fast timer do for the clock: the BIOS's count keeps its
 * 18.2 a second (PROVISIONAL: the run on Windows 95 did not ask).
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "D3TMR";

#define RATES 4

extern volatile DWORD t_count;
extern volatile WORD t_passed;
extern WORD t_divisor;
#pragma aux t_count "t_count_"
#pragma aux t_passed "t_passed_"
#pragma aux t_divisor "t_divisor_"
extern void t_real(void);
extern void t_16(void);
extern void t_32(void);
extern void t_pass(void);
extern void t_seg(void);
extern void t_old(void);

void halt(void);
#pragma aux halt = "hlt";

/* The chip's divisors for these rates, 1193182 over each; 0 is 65536, the BIOS's own. */
static const WORD rates[RATES] = {18, 100, 250, 1000};
static const WORD divisors[RATES] = {0, 11932, 4773, 1193};

static void set_divisor(WORD divisor)
{
    dos_out(0x43, 0x36);
    dos_out(0x40, (BYTE) divisor);
    dos_out(0x40, (BYTE) (divisor >> 8));
}

/* The real-time clock's seconds, BCD as INT 1Ah 02h answers. */
static BYTE second(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x0200);
    dos_int(0x1A, &regs);

    return (BYTE) (regs.dx >> 8);
}

static void next_second(void)
{
    BYTE now = second();

    while (second() == now) {
        halt();
    }
}

/* Within a tenth and one: what a second's ends allow. */
static int close_to(DWORD seen, WORD wanted)
{
    WORD slack = (WORD) (wanted / 10 + 1);

    return seen + slack >= wanted && seen <= (DWORD) wanted + slack;
}

/* The calls a second brings, and the BIOS's ticks in it. */
static DWORD count_calls(WORD divisor, DWORD *ticks_out)
{
    DWORD count;
    DWORD ticks;

    set_divisor(divisor);
    next_second();
    t_count = 0;
    ticks = dos_ticks();
    next_second();
    count = t_count;
    *ticks_out = dos_ticks() - ticks;
    set_divisor(0);

    return count;
}

static void measure(const char *mode)
{
    int i;

    for (i = 0; i < RATES; i++) {
        DWORD ticks;
        DWORD count = count_calls(divisors[i], &ticks);

        if (pm_raw()) {
            dos_line("raw_calls");
            dos_dec("n", (long) count);
            dos_flush();
        }
        dos_line("rate");
        dos_text("mode", mode);
        dos_dec("asked", rates[i]);
        dos_dec("kept", close_to(count, rates[i]));
        dos_flush();
    }
}

static void set_vector(WORD segment, WORD offset)
{
    dos_cli();
    dos_pokew(0, 0x08 * 4, offset);
    dos_pokew(0, 0x08 * 4 + 2, segment);
    dos_sti();
}

/* The fastest rate again, the BIOS's handler called for its share alone. */
static void pass_on(void)
{
    WORD at = PM_CODE(t_old);
    WORD old_offset = dos_peekw(0, 0x08 * 4);
    WORD old_segment = dos_peekw(0, 0x08 * 4 + 2);
    DWORD ticks;
    DWORD count;

    dos_pokew(dos_cs(), at, old_offset);
    dos_pokew(dos_cs(), (WORD) (at + 2), old_segment);
    t_divisor = divisors[RATES - 1];
    set_vector(dos_cs(), PM_CODE(t_pass));
    count = count_calls(t_divisor, &ticks);
    set_vector(old_segment, old_offset);
    if (pm_raw()) {
        dos_line("raw_passed");
        dos_dec("n", t_passed);
        dos_dec("ticks", (long) ticks);
        dos_flush();
    }
    dos_line("passed_on");
    dos_dec("asked", rates[RATES - 1]);
    dos_dec("kept", close_to(count, rates[RATES - 1]));
    dos_dec("bios_kept", close_to(ticks, rates[0]));
    dos_flush();
}

int dos_main(void)
{
    WORD old_offset = dos_peekw(0, 0x08 * 4);
    WORD old_segment = dos_peekw(0, 0x08 * 4 + 2);
    PmRegs old;
    PmRegs regs;

    dos_pokew(dos_cs(), PM_CODE(t_seg), dos_ds());
    set_vector(dos_cs(), PM_CODE(t_real));
    measure("real");
    set_vector(old_segment, old_offset);
    pass_on();
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    pm_regs(&old, 0);
    old.ebx = 0x08;
    pm_dpmi(0x0204, &old);
    pm_regs(&regs, 0);
    regs.ebx = 0x08;
    regs.ecx = dos_cs();
    regs.edx = pm_bits == 32 ? PM_CODE(t_32) : PM_CODE(t_16);
    pm_dpmi(0x0205, &regs);
    measure("protected");
    pm_regs(&regs, 0);
    regs.ebx = 0x08;
    regs.ecx = (WORD) old.ecx;
    regs.edx = old.edx;
    pm_dpmi(0x0205, &regs);
    dos_end(0);
    pm_exit(0);

    return 0;
}
