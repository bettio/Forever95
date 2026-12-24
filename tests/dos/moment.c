/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * MOMENT.EXE: DOS's time to the hundredth (ADR-356). The PC hears where a
 * second begins once one does. From there 2Ch keeps with the BIOS's ticks,
 * over the next second's start too: by 121 hundredths in 22 of them, a tick
 * more or less at either end. It steps by ticks of its own beside the BIOS's:
 * where the two fall together, one read finds no step and the next finds two,
 * so it moves at every other tick at the least.
 */
#include "kit.h"

const char dos_name[] = "MOMENT";

/* A minute's hundredths: a second's end may be the minute's. */
#define MINUTE 6000U
#define TICKS_IN_TWO_SECONDS 37
#define TICKS_WATCHED 22
#define MOVES_AT_LEAST 10
#define HUNDREDTHS_WATCHED 121
#define HUNDREDTHS_IN_TICK 6

/* 2Ch's seconds and hundredths, DH and DL, in one count. */
static WORD moment(void)
{
    DosRegs regs;

    dos_regs(&regs, 0x2C00);
    dos_int(0x21, &regs);

    return (WORD) ((regs.dx >> 8) * 100U + (regs.dx & 0xFFU));
}

int dos_main(void)
{
    WORD last = moment();
    WORD second = last / 100U;
    int passed = 0;
    int moved = 0;
    int tick;

    for (tick = 0; tick < TICKS_IN_TWO_SECONDS && last / 100U == second; tick++) {
        dos_wait(0);
        last = moment();
    }
    for (tick = 0; tick < TICKS_WATCHED; tick++) {
        WORD now;

        dos_wait(0);
        now = moment();
        passed += (int) ((now + MINUTE - last) % MINUTE);
        moved += now != last;
        last = now;
    }
    dos_line("hundredths");
    dos_dec("ticks", TICKS_WATCHED);
    dos_dec("moved", moved >= MOVES_AT_LEAST);
    dos_dec("kept", passed >= HUNDREDTHS_WATCHED - HUNDREDTHS_IN_TICK &&
                        passed <= HUNDREDTHS_WATCHED + HUNDREDTHS_IN_TICK);
    dos_flush();
    dos_end(0);

    return 0;
}
