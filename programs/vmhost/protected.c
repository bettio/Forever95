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
 * A POPF leaves the flag as it is, at privilege 3. So on Windows 95 the
 * interrupts that a program turns off by "pushf, cli" do not come back at the
 * popf (D3INT), and one that was written for plain DOS then waits for its
 * timer for ever. Where Vm.popf_restores says so, they do come back (ADR-719):
 * from a CLI right behind a PUSHF the guest runs with the trap flag set, and
 * the POPF that finds those very flags turns the interrupts on. If they leave
 * the stack any other way, or stay there for more than SECTION_STEPS, all is as
 * on Windows 95 again. So are a CLI by itself and a POPF whose PUSHF stands
 * elsewhere.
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
#define OPCODE_PUSHF 0x9CU
#define SECTION_STEPS 256U

/* Past the instruction: the guest goes on, unless its interrupts being on is what the host waits
 * for. */
static bool gone_past(const GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step)
{
    if (!window || (regs->eflags & CPU_FLAG_INTERRUPT) == 0) {
        return false;
    }
    *step = CpuStepStopped;
    event->vector = CPU_STOPPED_WINDOW;

    return true;
}

static uint32_t stack_at(const Vm *vm, const GuestRegs *regs)
{
    return cpu_segment_big(vm, regs->ss) ? regs->esp : regs->esp & OFFSET_MASK;
}

/* By the byte before. Where that is another instruction's last, only a POPF gives anything back. */
static bool behind_pushf(Vm *vm, const GuestRegs *regs)
{
    uint32_t mask = cpu_segment_big(vm, regs->cs) ? 0xFFFFFFFFU : OFFSET_MASK;
    uint8_t opcode = 0;

    return cpu_read(vm, regs->cs, (regs->eip - 1U) & mask, &opcode, 1) && opcode == OPCODE_PUSHF;
}

/* At a CLI. A program that steps through itself needs the trap flag for that. */
static void begin_section(Vm *vm, const GuestRegs *regs)
{
    uint32_t flags = regs->eflags & (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);

    if (vm->popf_restores && flags == CPU_FLAG_INTERRUPT && behind_pushf(vm, regs)) {
        vm->section.left = SECTION_STEPS;
        vm->section.ss = regs->ss;
        vm->section.esp = stack_at(vm, regs);
    }
}

/* An instruction of a section has run. A PUSHF pushed the trap flag too, which is not its own. */
static void step_taken(Vm *vm, GuestRegs *regs)
{
    CpuSection *section = &vm->section;
    uint32_t at = stack_at(vm, regs);
    uint16_t pushed;

    section->left--;
    if (section->popf_next) {
        section->left = 0;
        regs->eflags |= CPU_FLAG_INTERRUPT;
    } else if (section->pushf_next && cpu_read16(vm, regs->ss, at, &pushed)) {
        (void) cpu_write16(vm, regs->ss, at, (uint16_t) (pushed & ~CPU_FLAG_TRAP));
    }
}

void protected_begins(Vm *vm, GuestRegs *regs)
{
    CpuSection *section = &vm->section;
    Decode16Instruction next;
    uint32_t at = stack_at(vm, regs);

    if (section->left == 0) {
        return;
    }
    /* On again some other way, as by an STI, or with nothing left for a POPF to find. */
    if ((regs->eflags & CPU_FLAG_INTERRUPT) != 0 || regs->ss != section->ss || at > section->esp) {
        section->left = 0;
        return;
    }
    if (!decode_at(vm, regs, &next)) {
        next.kind = Decode16Plain;
    }
    section->popf_next = next.kind == Decode16Popf && at == section->esp;
    section->pushf_next = next.kind == Decode16Pushf;
    regs->eflags |= CPU_FLAG_TRAP;
}

bool protected_ended(Vm *vm, GuestRegs *regs, CpuEvent *event, bool window, cpu_step_t *step)
{
    Decode16Instruction instruction;

    if (vm->section.left != 0) {
        regs->eflags &= ~(uint32_t) CPU_FLAG_TRAP;
        if (*step == CpuStepFault && event->vector == DEBUG_EXCEPTION) {
            step_taken(vm, regs);
            return gone_past(regs, event, window, step);
        }
    }
    if (vm->shadow) {
        vm->shadow = false;
        regs->eflags &= ~(uint32_t) CPU_FLAG_TRAP;
        if (*step == CpuStepFault && event->vector == DEBUG_EXCEPTION) {
            return gone_past(regs, event, window, step);
        }
    }
    if (*step != CpuStepFault || event->vector != GENERAL_PROTECTION ||
        !decode_at(vm, regs, &instruction)) {
        return true;
    }

    uint32_t next = regs->eip + instruction.length;

    next = cpu_segment_big(vm, regs->cs) ? next : next & OFFSET_MASK;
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
        begin_section(vm, regs);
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
    case Decode16Control:
        regs->eip = next;
        return gone_past(regs, event, window, step);
    default:
        return true;
    }
}
