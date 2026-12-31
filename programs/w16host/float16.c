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
 * An error is told where the program waits for the coprocessor: the loader
 * makes each such place INT 3Dh (load16.c), and there the program's handler
 * is called for one that its control word does not mask.
 *
 * The coprocessor's state is the task's own, so what touches it is 16-bit
 * code that runs in the task, which every backend of the CPU interface can
 * run: short routines in a code block of the task's.
 */

#include "w16_handlers.h"

#include <stddef.h>

#include "decode16.h"
#include "dos_calls.h"

/* What a task's coprocessor starts with, and what of a program's word it is given. */
#define CONTROL_FIRST 0x1332U
#define CONTROL_TAKEN 0xFF3CU
#define CONTROL_ROUNDING 0x0C00U
#define ERRORS 0x003FU
#define ERROR_INVALID 0x0001U
#define ERROR_DENORMAL 0x0002U
#define ERROR_ZERO_DIVIDE 0x0004U
/* The errors a program is told, and what its handler finds in AX for the first, a zero divide. */
#define ERRORS_TOLD 0x003CU
#define TOLD_ZERO_DIVIDE 0x0083U
#define STACK_SLOTS 8U
#define TAG_EMPTY 3U
#define NO_ANSWER 0xFFFFU

/* __FPMATH's numbers, each asked of Windows 95 (run.w16_fpmath, and the handler's run.w16_fperror). */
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
#define CODE_TOLD 75U
#define CODE_RESUME 79U
#define CODE_MASK 86U
/* What the loader leaves of a wait before an instruction. */
#define NOP 0x90U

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
    /* CODE_TOLD, where a program's handler comes back to: DS and the frame before, as they were. */
    0x1F, /* pop ds */
    0x5D, /* pop bp */
    0x4D, /* dec bp */
    0xCB, /* retf */
    /* CODE_RESUME, the program goes on behind its INT 3Dh. */
    0x58, /* pop ax */
    0x83,
    0xC4,
    0x02, /* add sp, 2 */
    0x5D, /* pop bp */
    0x4D, /* dec bp */
    0xCF, /* iret */
    /* CODE_MASK, every error masked: into BX the control word before, into AX the status, and into
     * CX:DX where the last instruction is. */
    0x55, /* push bp */
    0x89,
    0xE5, /* mov bp, sp */
    0x83,
    0xEC,
    0x0E, /* sub sp, 14 */
    0xD9,
    0x76,
    0xF2, /* fnstenv [bp-14] */
    0x8B,
    0x5E,
    0xF2, /* mov bx, [bp-14] */
    0x83,
    0x4E,
    0xF2,
    0x3F, /* or word [bp-14], 3Fh */
    0x81,
    0x66,
    0xF4,
    0x7F,
    0x7F, /* and word [bp-12], 7F7Fh: no error waits */
    0xD9,
    0x66,
    0xF2, /* fldenv [bp-14] */
    0x8B,
    0x46,
    0xF4, /* mov ax, [bp-12] */
    0x8B,
    0x56,
    0xF8, /* mov dx, [bp-8] */
    0x8B,
    0x4E,
    0xFA, /* mov cx, [bp-6] */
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

/* The errors in the coprocessor's status, a routine of the task's asked only where it must be. */
static bool errors_of(W16Host *host, const GuestRegs *stack, uint16_t *errors_out)
{
    GuestRegs call = *stack;
    uint16_t status;

    if (!cpu_coprocessor_status(host->vm, &status)) {
        if (!run_code(host, &call, CODE_STATE)) {
            return false;
        }
        status = (uint16_t) (call.edx & DOS_OFFSET_MASK);
    }
    *errors_out = (uint16_t) (status & ERRORS);

    return true;
}

/*
 * The errors made since the last look. On Windows 95 the coprocessor raises
 * each at once that the program's control word does not mask, the invalid
 * operation and the denormal always; the library answers it as the
 * coprocessor answers a masked one, clears the status and remembers it: for
 * __FPMATH's status, but the invalid operation, and for the next wait those a
 * program is told. Here every one is masked (taken_control), so they are
 * found in the status, before anything clears it or asks.
 */
static bool note_errors(W16Host *host, const GuestRegs *stack)
{
    GuestRegs call = *stack;
    uint16_t raised = (uint16_t) (~host->float_control | ERROR_INVALID | ERROR_DENORMAL);
    uint16_t errors;

    if (!errors_of(host, stack, &errors)) {
        return false;
    }
    raised &= errors;
    if (raised == 0) {
        return true;
    }
    host->float_errors |= (uint16_t) (raised & ~ERROR_INVALID);
    host->float_waiting |= (uint16_t) (raised & ERRORS_TOLD);

    return run_code(host, &call, CODE_CLEAR);
}

/* BP where the stack is, as MOV BP,SP. */
static void set_frame(GuestRegs *regs)
{
    regs->ebp = (regs->ebp & ~DOS_OFFSET_MASK) | (regs->esp & DOS_OFFSET_MASK);
}

/*
 * The program's handler entered, for the first of the errors that wait; the
 * others are forgotten. Its stack is as Windows 95's library leaves it, which
 * a handler may go by (run.w16_fperror): the INT 3Dh's return address and flags, the frame of
 * the library's entry with the program's AX, and within it the one that
 * called the handler. DS stays the program's, where Windows 95's is the
 * library's own. A handler may leave for good, by a stack of its own.
 */
static bool enter_handler(W16Host *host, GuestRegs *regs)
{
    const uint16_t library = w16_global_selector(host->float_block);
    const uint16_t ds = regs->ds;
    GuestRegs entered = *regs;
    uint16_t told = TOLD_ZERO_DIVIDE;
    bool pushed;

    for (uint32_t error = ERROR_ZERO_DIVIDE; (host->float_waiting & error) == 0; error <<= 1) {
        told++;
    }
    host->float_waiting = 0;

    pushed = cpu_push16(host->vm, &entered, (uint16_t) regs->eflags) &&
             cpu_push16(host->vm, &entered, regs->cs) &&
             cpu_push16(host->vm, &entered, (uint16_t) regs->eip) &&
             cpu_push16(host->vm, &entered, (uint16_t) (regs->ebp + 1U));
    set_frame(&entered);
    pushed = pushed && cpu_push16(host->vm, &entered, ds) &&
             cpu_push16(host->vm, &entered, (uint16_t) regs->eax) &&
             cpu_push16(host->vm, &entered, library) &&
             cpu_push16(host->vm, &entered, CODE_RESUME) &&
             cpu_push16(host->vm, &entered, (uint16_t) (entered.ebp + 1U));
    set_frame(&entered);
    pushed = pushed && cpu_push16(host->vm, &entered, ds) &&
             cpu_push16(host->vm, &entered, library) && cpu_push16(host->vm, &entered, CODE_TOLD);
    if (!pushed) {
        return false;
    }
    w16_set_ax(&entered, told);
    entered.cs = (uint16_t) (host->float_handler >> 16);
    entered.eip = host->float_handler & DOS_OFFSET_MASK;
    *regs = entered;

    return true;
}

bool w16_float_wait(W16Host *host, GuestRegs *regs)
{
    if (!note_errors(host, regs) || host->float_waiting == 0) {
        return true;
    }
    if (host->float_handler == 0) {
        host->float_waiting = 0;
        return false;
    }

    return enter_handler(host, regs);
}

/* Whether nothing but what the loader left of waits lies between two places of the code. */
static bool only_waits(Vm *vm, uint16_t cs, uint32_t from, uint32_t to)
{
    uint8_t code = NOP;

    while (from < to && code == NOP && cpu_read(vm, cs, from, &code, 1)) {
        from++;
    }

    return from == to && code == NOP;
}

/*
 * A processor may raise what a program unmasked by a control word of its own,
 * at the next instruction that waits. It answers a masked error as Windows
 * 95's library answers one, so all are masked from there on (taken_control),
 * and the status tells of it later. An instruction that the error kept from
 * its result runs again, where the program has done nothing since; PROVISIONAL
 * where it has: the program goes on without the result.
 */
bool w16_float_error(W16Host *host, GuestRegs *regs)
{
    GuestRegs call = *regs;
    GuestRegs made = *regs;
    Decode16Instruction instruction;
    uint32_t raised;

    if (host->float_block == 0 || !run_code(host, &call, CODE_MASK)) {
        return false;
    }
    raised = call.eax & ~call.ebx & ERRORS;
    made.eip = call.edx & DOS_OFFSET_MASK;
    /* Newer processors keep no selector with it. */
    if (((call.ecx & DOS_OFFSET_MASK) != 0 && (call.ecx & DOS_OFFSET_MASK) != regs->cs) ||
        !decode_at(host->vm, &made, &instruction)) {
        return true;
    }
    if ((raised & (ERROR_INVALID | ERROR_DENORMAL | ERROR_ZERO_DIVIDE)) == 0 &&
        (instruction.operand_count == 0 || !instruction.operands[0].write)) {
        return true;
    }
    if (only_waits(host->vm, regs->cs, made.eip + instruction.length, regs->eip)) {
        regs->eip = made.eip;
    }

    return true;
}

static bool restart(W16Host *host, const GuestRegs *stack)
{
    GuestRegs call = *stack;

    host->float_errors = 0;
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
        done = note_errors(host, regs) && restart(host, regs);
        w16_set_ax(regs, 0);
        break;
    case FloatReset:
    case FloatEnd:
        /* An error that no wait has taken yet is gone with the rest. */
        done = restart(host, regs);
        w16_set_ax(regs, 0);
        break;
    case FloatHandler:
        host->float_handler = (regs->edx & DOS_OFFSET_MASK) << 16 | value;
        break;
    case FloatSetControl:
        done = note_errors(host, regs);
        host->float_control = value;
        call.eax = taken_control(value);
        done = done && run_code(host, &call, CODE_CONTROL);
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
        /* As the coprocessor has it, an invalid operation too until a wait takes it. */
        done = errors_of(host, regs, &value);
        w16_set_ax(regs, (uint16_t) (value | host->float_errors));
        break;
    case FloatClear:
        done = note_errors(host, regs) && run_code(host, &call, CODE_CLEAR);
        host->float_errors = 0;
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
