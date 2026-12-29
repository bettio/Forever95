/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Real-mode code in virtual-8086 mode with IOPL 0, told apart (ADR-952): the
 * same as the kernel's monitor does on a PC (kernel/arch/i386/vm86/run.c), for
 * a guest that an engine runs. INT n, HLT, a port and whatever touches the
 * interrupt flag are refused with one and the same fault, 0Dh with no error
 * code, and INT 3 and INTO with their gates'. The instruction says which it
 * was, and those of the flag are done here, on the guest's own stack.
 *
 * As a processor holds an interrupt back for one instruction after STI, the
 * window that an STI opens stops the run one instruction later: the guest runs
 * it with the trap flag set.
 */
#include "real.h"

#include <stdint.h>

#include "decode16.h"

#define DEBUG_EXCEPTION 1U
#define GENERAL_PROTECTION 13U
#define OFFSET_MASK 0xFFFFU
#define WORD_BITS 16U
#define FLAG_NESTED 0x4000U
#define FLAG_IOPL 0x3000U
/* What POPF and IRET change: the arithmetic flags, DF, IF and NT. */
#define FLAGS_TAKEN (0x0CD5U | CPU_FLAG_INTERRUPT | FLAG_NESTED)

static bool push(Vm *vm, GuestRegs *regs, uint32_t value, bool is_wide)
{
    return (!is_wide || cpu_push16(vm, regs, (uint16_t) (value >> WORD_BITS))) &&
           cpu_push16(vm, regs, (uint16_t) (value & OFFSET_MASK));
}

static bool pop(Vm *vm, GuestRegs *regs, uint32_t *value_out, bool is_wide)
{
    uint16_t low;
    uint16_t high = 0;

    if (!cpu_pop16(vm, regs, &low) || (is_wide && !cpu_pop16(vm, regs, &high))) {
        return false;
    }
    *value_out = low | ((uint32_t) high << WORD_BITS);

    return true;
}

/* CLI, STI, PUSHF, POPF or IRET; false, and nothing changed, where its stack is no memory. */
static bool do_flags(Vm *vm, GuestRegs *regs, const Decode16Instruction *instruction)
{
    GuestRegs next = *regs;
    uint32_t flags = regs->eflags;
    uint32_t ip = regs->eip + instruction->length;
    uint32_t cs = regs->cs;
    bool done = true;

    switch (instruction->kind) {
    case Decode16Cli:
        flags &= ~CPU_FLAG_INTERRUPT;
        break;
    case Decode16Sti:
        flags |= CPU_FLAG_INTERRUPT;
        break;
    case Decode16Pushf:
        /* IOPL 3, for a program that looks whether it may use CLI: as the kernel's monitor. */
        done = push(vm, &next, (flags & ~CPU_FLAG_TRAP) | FLAG_IOPL, instruction->operand32);
        break;
    case Decode16Popf:
        done = pop(vm, &next, &flags, instruction->operand32);
        break;
    default:
        done = pop(vm, &next, &ip, instruction->operand32) &&
               pop(vm, &next, &cs, instruction->operand32) &&
               pop(vm, &next, &flags, instruction->operand32);
        break;
    }
    if (!done) {
        return false;
    }
    next.eflags = (regs->eflags & ~FLAGS_TAKEN) | (flags & FLAGS_TAKEN);
    next.eip = ip & OFFSET_MASK;
    next.cs = (uint16_t) (cs & OFFSET_MASK);
    *regs = next;

    return true;
}

static bool window_opened(CpuEvent *event, cpu_step_t *step)
{
    *step = CpuStepStopped;
    event->vector = CPU_STOPPED_WINDOW;

    return true;
}

/* The refusal of an instruction itself, and not of something it could not reach. */
static bool is_refused(const CpuEvent *event, const Decode16Instruction *instruction)
{
    return event->error == 0 || (instruction->kind == Decode16Interrupt &&
                                 event->error == ((uint32_t) instruction->vector << 3) + 2U);
}

bool real_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step)
{
    Decode16Instruction instruction;
    bool after_sti = vm->shadow;
    bool was_on = (regs->eflags & CPU_FLAG_INTERRUPT) != 0;

    if (after_sti) {
        vm->shadow = false;
        regs->eflags &= ~(uint32_t) CPU_FLAG_TRAP;
        if (*step == CpuStepFault && event->vector == DEBUG_EXCEPTION) {
            return window_opened(event, step);
        }
    }
    if (*step != CpuStepFault || event->vector != GENERAL_PROTECTION ||
        !decode_at(vm, regs, &instruction) || !is_refused(event, &instruction)) {
        return true;
    }

    switch (instruction.kind) {
    case Decode16Interrupt:
        *step = CpuStepInterrupt;
        event->vector = instruction.vector;
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        return true;
    case Decode16Halt:
        *step = CpuStepHalt;
        regs->eip = (regs->eip + instruction.length) & OFFSET_MASK;
        return true;
    case Decode16Port:
        *step = CpuStepPort;
        event->address = instruction.port_in_dx ? regs->edx & OFFSET_MASK : instruction.port;
        return true;
    case Decode16Cli:
    case Decode16Sti:
    case Decode16Pushf:
    case Decode16Popf:
    case Decode16Iret:
        break;
    default:
        return true;
    }
    if (!do_flags(vm, regs, &instruction)) {
        return true;
    }
    if (!window || (regs->eflags & CPU_FLAG_INTERRUPT) == 0 || (was_on && !after_sti)) {
        return false;
    }
    if (instruction.kind == Decode16Sti && !was_on) {
        regs->eflags |= CPU_FLAG_TRAP;
        vm->shadow = true;
        return false;
    }

    return window_opened(event, step);
}
