/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * WIN87EM, the library through which compilers' programs reach the
 * coprocessor (ADR-890). They call one entry, __FPMATH, with a number in BX
 * and what it needs in AX, or DX:AX. With a coprocessor in the PC the
 * library only keeps, beside it, what a program asked for: the control word
 * as the program gave it, and where errors are told.
 *
 * The coprocessor's state is the task's own, so what touches it is 16-bit
 * code that runs in the task, which every backend of the CPU interface can
 * run: six short routines in a code block of the task's.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "dos_calls.h"

/* What a task's coprocessor starts with, and what of a program's word it is given. */
#define CONTROL_FIRST 0x1332U
#define CONTROL_TAKEN 0xFF3CU
#define CONTROL_ROUNDING 0x0C00U
#define ERRORS 0x003FU
#define STACK_SLOTS 8U
#define TAG_EMPTY 3U
#define NO_ANSWER 0xFFFFU

/* __FPMATH's numbers. */
typedef enum
{
    FloatBegin,
    FloatReset,
    FloatEnd,
    FloatHandler,
    FloatSetControl,
    FloatGetControl,
    FloatRound,
    FloatTake,
    FloatStatus,
    FloatClear,
    FloatDepth,
    FloatPresent,
    FloatNote
} float_number_t;

/* The task's 16-bit routines, each a far call that answers in registers, by where they start. */
#define CODE_START 0U
#define CODE_CONTROL 2U
#define CODE_CLEAR 11U
#define CODE_STATE 14U
#define CODE_ROUND 34U
#define CODE_TAKE 49U

static const uint8_t float_code[] = {
    /* CODE_START, a coprocessor as new, then its control word, AX. */
    0xDB,
    0xE3, /* fninit */
    /* CODE_CONTROL, the control word, AX. */
    0x55, /* push bp */
    0x89,
    0xE5, /* mov bp, sp */
    0x50, /* push ax */
    0xD9,
    0x6E,
    0xFE, /* fldcw [bp-2] */
    0xC9, /* leave */
    0xCB, /* retf */
    /* CODE_CLEAR, the errors forgotten. */
    0xDB,
    0xE2, /* fnclex */
    0xCB, /* retf */
    /* CODE_STATE, into DX the status word and into CX the tags. */
    0x55, /* push bp */
    0x89,
    0xE5, /* mov bp, sp */
    0x83,
    0xEC,
    0x0E, /* sub sp, 14 */
    0xD9,
    0x76,
    0xF2, /* fnstenv [bp-14] */
    0xD9,
    0x66,
    0xF2, /* fldenv [bp-14] */
    0x8B,
    0x56,
    0xF4, /* mov dx, [bp-12] */
    0x8B,
    0x4E,
    0xF6, /* mov cx, [bp-10] */
    0xC9, /* leave */
    0xCB, /* retf */
    /* CODE_ROUND, ST made whole with the control word AX, then CX again. */
    0x55, /* push bp */
    0x89,
    0xE5, /* mov bp, sp */
    0x50, /* push ax */
    0x51, /* push cx */
    0xD9,
    0x6E,
    0xFE, /* fldcw [bp-2] */
    0xD9,
    0xFC, /* frndint */
    0xD9,
    0x6E,
    0xFC, /* fldcw [bp-4] */
    0xC9, /* leave */
    0xCB, /* retf */
    /* CODE_TAKE, ST taken off as a long into DX:AX, with the control word AX, then CX again. */
    0x55, /* push bp */
    0x89,
    0xE5, /* mov bp, sp */
    0x50, /* push ax */
    0x51, /* push cx */
    0x83,
    0xEC,
    0x04, /* sub sp, 4 */
    0xD9,
    0x6E,
    0xFE, /* fldcw [bp-2] */
    0xDB,
    0x5E,
    0xF8, /* fistp dword [bp-8] */
    0x9B, /* fwait */
    0xD9,
    0x6E,
    0xFC, /* fldcw [bp-4] */
    0x8B,
    0x46,
    0xF8, /* mov ax, [bp-8] */
    0x8B,
    0x56,
    0xFA, /* mov dx, [bp-6] */
    0xC9, /* leave */
    0xCB, /* retf */
};

/*
 * The word the coprocessor is given for the program's own. STAND-IN: every
 * error is masked, so that the coprocessor answers it by itself and only its
 * status says so: the kernel has no handler for its exceptions, and a PC
 * would wait for one at the next instruction. Windows 95 leaves those the
 * program did not mask to raise one, and always the invalid operation and
 * the denormal, which the library answers.
 */
static uint16_t taken_control(uint16_t control)
{
    return (uint16_t) ((control & CONTROL_TAKEN) | ERRORS);
}

/* One of the task's routines run, @p call its registers; false when it cannot be. */
static bool run_code(W16Host *host, GuestRegs *call, uint16_t start)
{
    if (host->float_block == 0) {
        uint16_t handle = w16_global_alloc_code(host->global, sizeof(float_code));

        if (handle == 0 ||
            !cpu_write(host->vm, w16_global_selector(handle), 0, float_code, sizeof(float_code))) {
            return false;
        }
        host->float_block = handle;
    }

    return w16_call_far(host, call, w16_global_selector(host->float_block), start, NULL, 0) ==
           CpuRunReturned;
}

static bool restart(W16Host *host, const GuestRegs *stack)
{
    GuestRegs call = *stack;

    host->float_control = CONTROL_FIRST;
    call.eax = taken_control(CONTROL_FIRST);

    return run_code(host, &call, CODE_START);
}

bool w16_float_start(W16Host *host, const GuestRegs *stack)
{
    if (!host->float_wanted || host->float_block != 0) {
        return true;
    }

    return restart(host, stack);
}

/* How many of the coprocessor's eight registers hold a number, by their tags. */
static uint16_t depth_of(uint16_t tags)
{
    uint16_t depth = 0;

    for (uint32_t slot = 0; slot < STACK_SLOTS; slot++) {
        if (((tags >> (2U * slot)) & TAG_EMPTY) != TAG_EMPTY) {
            depth++;
        }
    }

    return depth;
}

/* __FPMATH: the number in BX; Windows 95's own leaves nothing a caller could use in BX and CX. */
cpu_next_t fp16_FPMath(W16Host *host, GuestRegs *regs)
{
    uint16_t value = (uint16_t) (regs->eax & DOS_OFFSET_MASK);
    uint16_t control = taken_control(host->float_control);
    GuestRegs call = *regs;
    bool done = true;

    switch (regs->ebx & DOS_OFFSET_MASK) {
    case FloatBegin:
    case FloatReset:
    case FloatEnd:
        done = restart(host, regs);
        w16_set_ax(regs, 0);
        break;
    case FloatHandler:
        host->float_handler = (regs->edx & DOS_OFFSET_MASK) << 16 | value;
        break;
    case FloatSetControl:
        host->float_control = value;
        call.eax = taken_control(value);
        done = run_code(host, &call, CODE_CONTROL);
        w16_set_ax(regs, value & CONTROL_TAKEN);
        break;
    case FloatGetControl:
        w16_set_ax(regs, host->float_control);
        break;
    case FloatRound:
    case FloatTake:
        call.eax = (control & ~CONTROL_ROUNDING) | (value & CONTROL_ROUNDING);
        call.ecx = control;
        if ((regs->ebx & DOS_OFFSET_MASK) == FloatRound) {
            done = run_code(host, &call, CODE_ROUND);
            break;
        }
        done = run_code(host, &call, CODE_TAKE);
        w16_set_dx_ax(regs, (call.edx & DOS_OFFSET_MASK) << 16 | (call.eax & DOS_OFFSET_MASK));
        break;
    case FloatStatus:
        done = run_code(host, &call, CODE_STATE);
        w16_set_ax(regs, (uint16_t) (call.edx & ERRORS));
        break;
    case FloatClear:
        done = run_code(host, &call, CODE_CLEAR);
        w16_set_ax(regs, 0);
        break;
    case FloatDepth:
        done = run_code(host, &call, CODE_STATE);
        call.eax = depth_of((uint16_t) (call.ecx & DOS_OFFSET_MASK));
        w16_set_dx_ax(regs, call.eax << 16 | call.eax);
        break;
    case FloatPresent:
        w16_set_ax(regs, 1);
        break;
    case FloatNote:
        break;
    default:
        w16_set_dx_ax(regs, (uint32_t) NO_ANSWER << 16 | NO_ANSWER);
        break;
    }

    return done && cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}
