/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * POPF: what becomes of a DPMI client's interrupts when it turns them off by
 * "pushf, cli" and the flags leave the stack again (ADR-719): by a POPF, by a
 * POP, by both, with a pair inside another, an INT of DOS's in between, or
 * after a long way; and whether the timer still ticks for a program that reads
 * its count so, as those for plain DOS do.
 *
 *   /B:16 or /B:32   the client's width
 */
#include "pm.h"

const char dos_name[] = "POPF";

#define TRAP_FLAG 0x0100U
/* The timer's count goes down twice in a tick, 2 at a time: more than two ticks. */
#define COUNTED_AT_MOST 0x50000UL

void plain(void);
WORD popped(void);
WORD put_back(void);
WORD inner(void);
WORD seen(void);
WORD through_dos(void);
void far_away(void);
WORD count(void);
extern void big(void);
void call_big(const DWORD *address);
#pragma aux call_big parm[bx];

/* INT 31h 0901h turns the virtual interrupt flag on, 0902h asks for it. */
static WORD interrupts(WORD function)
{
    PmRegs regs;

    pm_regs(&regs, 0);
    pm_dpmi(function, &regs);

    return (WORD) (regs.eax & 0xFFU);
}

static void after(const char *what)
{
    WORD on = interrupts(0x0902);

    dos_line("after");
    dos_text("of", what);
    dos_dec("on", on);
    dos_flush();
    interrupts(0x0901);
}

static void code_in_a_big_segment(void)
{
    DWORD address[2];
    DWORD base = pm_base(dos_cs());
    PmRegs regs;

    pm_regs(&regs, 0);
    regs.ecx = 1;
    pm_dpmi(0x0000, &regs);
    address[0] = PM_CODE(big);
    address[1] = (WORD) regs.eax;
    pm_regs(&regs, 0);
    regs.ebx = address[1];
    regs.ecx = base >> 16;
    regs.edx = base & 0xFFFFU;
    pm_dpmi(0x0007, &regs);
    regs.ecx = 0;
    regs.edx = 0xFFFFU;
    pm_dpmi(0x0008, &regs);
    /* Code that can be read, privilege 3, Big. */
    regs.ecx = 0x40FAU;
    pm_dpmi(0x0009, &regs);
    call_big(address);
    after("big");
}

static int tick_comes(void)
{
    DWORD from = dos_ticks();
    DWORD counted = 0;
    WORD last = count();

    while (counted < COUNTED_AT_MOST) {
        WORD now = count();

        counted += (WORD) (last - now);
        last = now;
        if (dos_ticks() != from) {
            return 1;
        }
    }

    return 0;
}

static void client(void)
{
    WORD answer;

    interrupts(0x0901);
    plain();
    after("popf");
    popped();
    after("pop");
    put_back();
    after("pop_push_popf");
    answer = inner();
    dos_line("inside");
    dos_dec("on", answer & 0xFFU);
    dos_flush();
    after("both");
    answer = seen();
    dos_line("seen_inside");
    dos_dec("trap", (answer & TRAP_FLAG) != 0);
    dos_flush();
    interrupts(0x0901);
    through_dos();
    after("int_21");
    far_away();
    after("long_way");
    code_in_a_big_segment();
    answer = (WORD) tick_comes();
    interrupts(0x0901);
    dos_line("timer");
    dos_dec("ticks", answer);
    dos_flush();
}

int dos_main(void)
{
    if (!pm_enter()) {
        dos_end(0);
        return 1;
    }
    client();
    dos_end(0);
    pm_exit(0);

    return 0;
}
