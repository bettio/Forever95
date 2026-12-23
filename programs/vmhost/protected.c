/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DPMI client's protected-mode code, told apart (ADR-336). At privilege 3
 * the processor refuses what is the host's to do with one and the same fault,
 * 0Dh: an INT names its vector in the error code, while CLI, STI, HLT and the
 * ports leave it 0, as a bad access does. The instruction says which it was.
 *
 * CLI and STI change the interrupt flag the guest sees in its own registers
 * and nothing else. As the processor holds an interrupt back for one
 * instruction after STI, so that a handler's "sti, iret" is not entered again
 * on its own stack, the window opens one instruction later: the guest runs it
 * with the trap flag set, unless it is stepping through itself.
 *
 * CLTS, INVD, WBINVD and moves to and from the control, debug and test
 * registers do nothing: Windows 95's host passes over them, a register read
 * left as it was (D3EXC; PROVISIONAL for INVD and the test registers).
 */
#include "protected.h"

#include "decode16.h"

#define DEBUG_EXCEPTION 1U
#define GENERAL_PROTECTION 13U
#define OFFSET_MASK 0xFFFFU

/* Whether the two-byte instruction at @p opcode is one the host passes over. */
static bool passed_over(const uint8_t *opcode, uint32_t available)
{
    if (available < 2 || opcode[0] != 0x0F) {
        return false;
    }
    switch (opcode[1]) {
    case 0x06:
    case 0x08:
    case 0x09:
    case 0x20:
    case 0x21:
    case 0x22:
    case 0x23:
    case 0x24:
    case 0x26:
        return true;
    default:
        return false;
    }
}

/* Past the instruction: the guest goes on, unless its interrupts being on is what the host waits for. */
static bool gone_past(const GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step)
{
    if (!window || (regs->eflags & CPU_FLAG_INTERRUPT) == 0) {
        return false;
    }
    *step = CpuStepStopped;
    event->vector = CPU_STOPPED_WINDOW;

    return true;
}

bool protected_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step)
{
    uint8_t bytes[DECODE16_INSTRUCTION_MAX];
    Decode16Instruction instruction;
    uint32_t got = 0;
    bool big = cpu_segment_big(vm, regs->cs);

    if (vm->shadow) {
        vm->shadow = false;
        regs->eflags &= ~(uint32_t) CPU_FLAG_TRAP;
        if (*step == CpuStepFault && event->vector == DEBUG_EXCEPTION) {
            return gone_past(regs, event, window, step);
        }
    }
    if (*step != CpuStepFault || event->vector != GENERAL_PROTECTION) {
        return true;
    }
    while (got < sizeof(bytes) && cpu_read(vm, regs->cs, regs->eip + got, &bytes[got], 1)) {
        got++;
    }
    if (!decode_instruction(bytes, got, big, regs, &instruction)) {
        return true;
    }

    uint32_t next = regs->eip + instruction.length;

    next = big ? next : next & OFFSET_MASK;
    switch (instruction.kind) {
    case Decode16Interrupt:
        *step = CpuStepInterrupt;
        event->vector = instruction.vector;
        regs->eip = next;
        return true;
    case Decode16Halt:
        *step = CpuStepHalt;
        regs->eip = next;
        return true;
    case Decode16Port:
        *step = CpuStepPort;
        event->address = instruction.port_in_dx ? regs->edx & OFFSET_MASK : instruction.port;
        return true;
    case Decode16Cli:
        regs->eflags &= ~(uint32_t) CPU_FLAG_INTERRUPT;
        regs->eip = next;
        return false;
    case Decode16Sti:
        regs->eip = next;
        if (window && (regs->eflags & (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP)) == 0) {
            regs->eflags |= CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP;
            vm->shadow = true;
            return false;
        }
        regs->eflags |= CPU_FLAG_INTERRUPT;
        return gone_past(regs, event, window, step);
    default:
        if (event->error != 0 ||
            !passed_over(&bytes[instruction.prefix_bytes], got - instruction.prefix_bytes)) {
            return true;
        }
        regs->eip = next;
        return gone_past(regs, event, window, step);
    }
}
