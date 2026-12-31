/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "fpu.h"

#include "cpu.h"
#include "cpu_sse.h"
#include "libk.h"

/*
 * CR0.MP: WAIT honours TS. CR0.EM: every x87 instruction raises #NM. CR0.TS:
 * task switched. CR0.NE: an error is #MF, not a signal to the interrupt
 * controller.
 */
#define CR0_MONITOR_COPROCESSOR 0x00000002U
#define CR0_EMULATION 0x00000004U
#define CR0_TASK_SWITCHED 0x00000008U
#define CR0_NUMERIC_ERROR 0x00000020U

/* A 386 cannot set it, and has no CR0.NE. */
#define EFLAGS_ALIGNMENT_CHECK 0x00040000U

/* The errors in the status word, and at the same places their masks in the control word. */
#define ERROR_INVALID 0x01U
#define ERROR_DENORMAL 0x02U
#define ERROR_ZERO_DIVIDE 0x04U
#define ERROR_OVERFLOW 0x08U
#define ERROR_UNDERFLOW 0x10U
#define ERROR_PRECISION 0x20U
#define ERRORS 0x3FU
/* An unmasked one is there: the error summary, and the busy bit that goes with it. */
#define STATUS_ERROR_WAITS 0x8080U

/* The control and the status word in what FNSAVE writes. */
#define STATE_CONTROL 0U
#define STATE_STATUS 4U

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

static bool has_numeric_error(void)
{
    uint32_t before;
    uint32_t changed;

    __asm__ __volatile__("pushfl\n\t"
                         "popl %0\n\t"
                         "movl %0, %1\n\t"
                         "xorl %2, %1\n\t"
                         "pushl %1\n\t"
                         "popfl\n\t"
                         "pushfl\n\t"
                         "popl %1\n\t"
                         "pushl %0\n\t"
                         "popfl"
                         : "=&r"(before), "=&r"(changed)
                         : "i"(EFLAGS_ALIGNMENT_CHECK)
                         : "cc");

    return ((before ^ changed) & EFLAGS_ALIGNMENT_CHECK) != 0;
}

bool fpu_init(void)
{
    uint32_t cr0 = cpu_read_cr0();

    /*
     * TS stays clear for good: a lazy switch would need #NM, which the
     * contract rules out. With NE an error that a program unmasked comes as an
     * exception (ADR-830). Without it a PC's unit waits at the next instruction
     * for IRQ 13, which is masked, and the program stands still: a 386's does.
     */
    cr0 &= ~(CR0_EMULATION | CR0_TASK_SWITCHED);
    cr0 |= CR0_MONITOR_COPROCESSOR | (has_numeric_error() ? CR0_NUMERIC_ERROR : 0U);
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

fpu_error_t fpu_error(void)
{
    uint16_t status;
    uint16_t control;

    /* Neither waits, so neither raises it again. */
    __asm__ __volatile__("fnstsw %0\n\t"
                         "fnstcw %1"
                         : "=m"(status), "=m"(control));

    uint32_t raised = status & ~(uint32_t) control;

    if ((raised & (ERROR_INVALID | ERROR_DENORMAL)) != 0) {
        return FpuErrorInvalid;
    }
    if ((raised & ERROR_ZERO_DIVIDE) != 0) {
        return FpuErrorZeroDivide;
    }
    if ((raised & ERROR_OVERFLOW) != 0) {
        return FpuErrorOverflow;
    }
    if ((raised & ERROR_UNDERFLOW) != 0) {
        return FpuErrorUnderflow;
    }

    return (raised & ERROR_PRECISION) != 0 ? FpuErrorInexact : FpuErrorNone;
}

void fpu_state_go_on(FpuState *state)
{
    uint16_t control;
    uint16_t status;

    memcpy(&control, &state->bytes[STATE_CONTROL], sizeof(control));
    memcpy(&status, &state->bytes[STATE_STATUS], sizeof(status));
    /* The processor makes the summary anew from what is left; one that is emulated may not. */
    status &= (uint16_t) ~((~(uint32_t) control & ERRORS) | STATUS_ERROR_WAITS);
    memcpy(&state->bytes[STATE_STATUS], &status, sizeof(status));
}

void fpu_save(FpuState *state)
{
    __asm__ __volatile__("fnsave %0" : "=m"(*state));
}

void fpu_restore(const FpuState *state)
{
    /*
     * FRSTOR waits: an error that the unit holds, as that of a thread that has
     * ended, would be this one's exception, in the kernel. QEMU's processor
     * does not look here, a PC's does.
     */
    __asm__ __volatile__("fnclex\n\t"
                         "frstor %0"
                         :
                         : "m"(*state));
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
