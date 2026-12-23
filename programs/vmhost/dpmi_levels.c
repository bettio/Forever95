/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI host's ways between a client's code and real mode's (ADR-337).
 *
 * What is to go on when a handler returns is kept here as a level, never on
 * the guest's stack, which holds no more than the way back to a HLT in the
 * ROM. Where that stack is then says which level it was, so a program that
 * leaves a handler by a jump and never returns from it upsets nothing.
 */
#include "dpmi_state.h"

#include <stddef.h>

/* What a real-mode handler answers in the flags: the arithmetic ones, DF, and IF. */
#define FLAGS_ANSWERED 0x0ED5U

uint32_t dpmi_real_vector(Vm *vm, uint8_t vector)
{
    uint16_t offset = 0;
    uint16_t segment = 0;

    (void) cpu_low_read16(vm, 0, vector * 4U, &offset);
    (void) cpu_low_read16(vm, 0, vector * 4U + 2U, &segment);

    return ((uint32_t) segment << 16) | offset;
}

void dpmi_set_real_vector(Vm *vm, uint8_t vector, uint32_t handler)
{
    (void) cpu_low_write16(vm, 0, vector * 4U, (uint16_t) (handler & DPMI_WORD));
    (void) cpu_low_write16(vm, 0, vector * 4U + 2U, (uint16_t) (handler >> 16));
}

static DpmiLevel *level_push(Dpmi *dpmi, const Vm *vm, const GuestRegs *regs, dpmi_level_t kind)
{
    DpmiLevel *level = dpmi->spare;

    if (level != NULL) {
        dpmi->spare = level->under;
    } else {
        level = dpmi_take(dpmi, sizeof(*level));
        if (level == NULL) {
            return NULL;
        }
    }
    level->under = dpmi->level;
    level->client = dpmi->client;
    level->kind = kind;
    level->mode = vm->mode;
    level->regs = *regs;
    dpmi->level = level;

    return level;
}

void dpmi_level_drop(Dpmi *dpmi)
{
    DpmiLevel *level = dpmi->level;

    dpmi->level = level->under;
    level->under = dpmi->spare;
    dpmi->spare = level;
}

/*
 * The level whose code came back: the one that left its stack where @p regs
 * have it, else, for a handler that leaves some words there, as INT 25h's
 * does its flags, the newest that returns in this mode.
 */
static DpmiLevel *level_returning(const Dpmi *dpmi, const Vm *vm, const GuestRegs *regs)
{
    DpmiLevel *newest = NULL;

    for (DpmiLevel *level = dpmi->level; level != NULL; level = level->under) {
        if (level->returns_in != vm->mode) {
            continue;
        }
        if (level->ss == regs->ss && level->esp == regs->esp) {
            return level;
        }
        if (newest == NULL) {
            newest = level;
        }
    }

    return newest;
}

void dpmi_level_return(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiLevel *level = level_returning(dpmi, vm, regs);

    if (level == NULL) {
        return;
    }

    GuestRegs next = level->regs;

    if (level->kind == DpmiLevelReflected) {
        next.eax = regs->eax;
        next.ebx = regs->ebx;
        next.ecx = regs->ecx;
        next.edx = regs->edx;
        next.esi = regs->esi;
        next.edi = regs->edi;
        next.ebp = regs->ebp;
        next.eflags = (next.eflags & ~FLAGS_ANSWERED) | (regs->eflags & FLAGS_ANSWERED);
    }
    vm->mode = level->mode;
    while (dpmi->level != level) {
        dpmi_level_drop(dpmi);
    }
    dpmi_level_drop(dpmi);
    *regs = next;
}

/*
 * A real-mode handler entered from protected mode, on the stack in the area
 * the program gave at its switch, with the segment registers it had then
 * (D3INT); its IRET goes to the ROM.
 */
static bool real_enter(Dpmi *dpmi, Vm *vm, GuestRegs *regs, dpmi_level_t kind, uint16_t segment,
                       uint16_t offset)
{
    const DpmiClient *client = dpmi->client;
    DpmiLevel *level = level_push(dpmi, vm, regs, kind);

    if (level == NULL) {
        return false;
    }
    vm->mode = CpuModeReal;
    regs->ds = client->real.ds;
    regs->es = client->real.es;
    regs->fs = client->real.fs;
    regs->gs = client->real.gs;
    regs->ss = client->area;
    regs->esp = DPMI_REAL_SP;
    regs->cs = DOS_STUB_SEGMENT;
    regs->eip = DPMI_AT_RETURN;
    level->returns_in = CpuModeReal;
    level->ss = regs->ss;
    level->esp = regs->esp;
    if (cpu_interrupt_enter(vm, regs, segment, offset)) {
        return true;
    }
    /* The area named at the switch is no memory: nothing was entered. */
    vm->mode = level->mode;
    *regs = level->regs;
    dpmi_level_drop(dpmi);

    return false;
}

cpu_next_t dpmi_reflect(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint32_t handler = dpmi_real_vector(vm, vector);

    return real_enter(dpmi, vm, regs, DpmiLevelReflected, (uint16_t) (handler >> 16),
                      (uint16_t) (handler & DPMI_WORD))
               ? CpuGoOn
               : dpmi_lost(dpmi);
}

bool dpmi_enter_real(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t segment, uint16_t offset)
{
    return real_enter(dpmi, vm, regs, DpmiLevelInterrupt, segment, offset);
}

bool dpmi_deliver(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint8_t vector)
{
    uint32_t handler = dpmi_real_vector(vm, vector);

    return vm->mode == CpuModeProtected &&
           dpmi_enter_real(dpmi, vm, regs, (uint16_t) (handler >> 16),
                           (uint16_t) (handler & DPMI_WORD));
}
