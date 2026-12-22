/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fpu.h"

#include "cpu.h"
#include "cpu_sse.h"

/* CR0.MP: WAIT honours TS. CR0.EM: every x87 instruction raises #NM. CR0.TS: task switched. */
#define CR0_MONITOR_COPROCESSOR 0x00000002U
#define CR0_EMULATION 0x00000004U
#define CR0_TASK_SWITCHED 0x00000008U

/* The FNINIT control word with its reserved bits masked out, and the six exception masks. */
#define CONTROL_WORD_DEFINED_BITS 0x1F3FU
#define CONTROL_WORD_AFTER_INIT 0x033FU

/* Nothing an x87 can write, so reading it back means no x87 answered. */
#define NO_ANSWER 0x5A5AU

/* Programs use the SSE registers, so a switch keeps them too. */
static bool sse_kept;

/* FXSAVE's area after FNINIT and with MXCSR as a reset leaves it: every exception masked. */
static const FpuThreadState initial_state = {.bytes = {
                                                 [0] = 0x7F,
                                                 [1] = 0x03,
                                                 [24] = 0x80,
                                                 [25] = 0x1F,
                                             }};

bool fpu_init(void)
{
    uint32_t cr0 = cpu_read_cr0();

    /*
     * TS stays clear for good: a lazy switch would need #NM, which the
     * contract rules out. NE does not exist on a 386, so it is left as the
     * CPU came up.
     */
    cr0 &= ~(CR0_EMULATION | CR0_TASK_SWITCHED);
    cr0 |= CR0_MONITOR_COPROCESSOR;
    cpu_write_cr0(cr0);

    sse_kept = cpu_sse_reported();
    if (sse_kept) {
        cpu_sse_enable();
    }

    fpu_start(0);

    return sse_kept;
}

/*
 * The probe from the 80387 manual: with no unit present, the no-wait stores
 * write nothing and the sentinels survive.
 */
bool fpu_is_present(void)
{
    uint16_t status = NO_ANSWER;
    uint16_t control = NO_ANSWER;

    __asm__ __volatile__("fninit\n\t"
                         "fnstsw %0\n\t"
                         "fnstcw %1"
                         : "+m"(status), "+m"(control));

    return status == 0 && (control & CONTROL_WORD_DEFINED_BITS) == CONTROL_WORD_AFTER_INIT;
}

void fpu_save(FpuState *state)
{
    __asm__ __volatile__("fnsave %0" : "=m"(*state));
}

void fpu_restore(const FpuState *state)
{
    __asm__ __volatile__("frstor %0" : : "m"(*state));
}

void fpu_keep(FpuThreadState *state)
{
    if (sse_kept) {
        cpu_sse_save(state);
    } else {
        fpu_save((FpuState *) state);
    }
}

void fpu_give_back(const FpuThreadState *state)
{
    if (sse_kept) {
        cpu_sse_restore(state);
    } else {
        fpu_restore((const FpuState *) state);
    }
}

void fpu_start(uint16_t control)
{
    if (sse_kept) {
        cpu_sse_restore(&initial_state);
    } else {
        __asm__ __volatile__("fninit");
    }
    if (control != 0) {
        __asm__ __volatile__("fldcw %0" : : "m"(control));
    }
}
