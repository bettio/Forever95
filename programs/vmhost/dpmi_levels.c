/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The DPMI host's ways between a client's code and real mode's (ADR-337, 341).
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
#define SEGMENT_LAST 0xFFFFU
#define PARAGRAPH 16U

/* What an exception's handler finds above its return address, and may change. */
enum
{
    FrameError,
    FrameIp,
    FrameCs,
    FrameFlags,
    FrameSp,
    FrameSs,
    FrameFields
};

/* The room above that frame: DPMI 1.0 has a longer one there, Windows 95 zeros (D3EXC). */
#define FRAME_ROOM 32U

uint32_t dpmi_real_vector(Vm *vm, uint8_t vector)
{
    uint16_t offset = 0;
    uint16_t segment = 0;

    (void) cpu_low_read16(vm, 0, vector * 4U, &offset);
    (void) cpu_low_read16(vm, 0, vector * 4U + 2U, &segment);

    return ((uint32_t) segment << 16) | offset;
}

uint32_t dpmi_real_handler(Vm *vm, uint8_t vector)
{
    uint32_t handler = dpmi_real_vector(vm, vector);

    dos_say_unused(vm, vector, (uint16_t) (handler >> 16), (uint16_t) (handler & DPMI_WORD));

    return handler;
}

void dpmi_set_real_vector(Vm *vm, uint8_t vector, uint32_t handler)
{
    (void) cpu_low_write16(vm, 0, vector * 4U, (uint16_t) (handler & DPMI_WORD));
    (void) cpu_low_write16(vm, 0, vector * 4U + 2U, (uint16_t) (handler >> 16));
}

/* @p client's code runs from here on. */
static void client_runs(Dpmi *dpmi, Vm *vm, DpmiClient *client)
{
    dpmi->client = client;
    vm->wide = client->wide;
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
    level->locked = false;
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

/* The part of ESP that is a place on @p ss: all of it where that is Big, SP where it is not. */
static uint32_t stack_place(const Vm *vm, uint16_t ss, uint32_t esp)
{
    return cpu_segment_big(vm, ss) ? esp : esp & DPMI_WORD;
}

/*
 * The level whose code came back: the one that left its stack where @p regs
 * have it, else, for a handler that leaves some words there, as INT 25h's
 * does its flags, the newest that returns in this mode.
 */
static DpmiLevel *level_returning(const Dpmi *dpmi, const Vm *vm, const GuestRegs *regs)
{
    uint32_t place = stack_place(vm, regs->ss, regs->esp);
    DpmiLevel *newest = NULL;

    for (DpmiLevel *level = dpmi->level; level != NULL; level = level->under) {
        if (level->kind == DpmiLevelSwitched || level->returns_in != vm->mode) {
            continue;
        }
        if (level->ss == regs->ss && level->esp == place) {
            return level;
        }
        if (newest == NULL) {
            newest = level;
        }
    }

    return newest;
}

/* The FLAGS the IRET of a vector's stub will take, when @p regs are at one: past its HLT. */
static bool stub_frame(const Dpmi *dpmi, Vm *vm, const GuestRegs *regs, uint32_t *at_out,
                       uint16_t *flags_out)
{
    uint32_t place = regs->eip & DPMI_WORD;

    if (vm->mode != CpuModeProtected || regs->cs != dpmi->client->rom_selector ||
        place >= DPMI_STUBS_END || place % 2U == 0) {
        return false;
    }
    *at_out = stack_place(vm, regs->ss, regs->esp) + (dpmi->client->wide ? 8U : 4U);

    return cpu_read16(vm, regs->ss, *at_out, flags_out);
}

void dpmi_stub_entered(const Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    uint32_t at;
    uint16_t flags;

    if (stub_frame(dpmi, vm, regs, &at, &flags)) {
        regs->eflags = (regs->eflags & ~(uint32_t) CPU_FLAG_INTERRUPT) |
                       (flags & CPU_FLAG_INTERRUPT);
    }
}

void dpmi_stub_answers(const Dpmi *dpmi, Vm *vm, const GuestRegs *regs)
{
    uint32_t at;
    uint16_t flags;

    if (stub_frame(dpmi, vm, regs, &at, &flags)) {
        flags = (uint16_t) ((flags & ~FLAGS_ANSWERED) | (regs->eflags & FLAGS_ANSWERED));
        (void) cpu_write16(vm, regs->ss, at, flags);
    }
}

/*
 * What the handler of the exception that came to @p next leaves: its own
 * registers, but for those its frame has, which is where its far return left
 * the stack. A 16-bit client's has the lower halves alone.
 */
static bool exception_left(Vm *vm, const GuestRegs *regs, GuestRegs *next)
{
    GuestRegs came = *next;
    uint32_t frame[FrameFields];

    *next = *regs;
    for (uint32_t at = 0; at < FrameFields; at++) {
        if (!cpu_pop(vm, next, &frame[at])) {
            return false;
        }
    }
    next->eip = came.eip;
    next->esp = came.esp;
    next->eflags = came.eflags;
    cpu_answer(vm, &next->eip, frame[FrameIp]);
    cpu_answer(vm, &next->esp, frame[FrameSp]);
    cpu_answer(vm, &next->eflags, frame[FrameFlags]);
    next->cs = (uint16_t) (frame[FrameCs] & DPMI_WORD);
    next->ss = (uint16_t) (frame[FrameSs] & DPMI_WORD);

    return true;
}

cpu_next_t dpmi_level_return(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiLevel *level = level_returning(dpmi, vm, regs);

    if (level == NULL) {
        return CpuGoOn;
    }

    GuestRegs next = level->regs;
    dpmi_level_t kind = level->kind;

    /* What these two leave is read in the mode they return from. */
    if ((kind == DpmiLevelCallback && !dpmi_block_take(vm, regs, &next)) ||
        (kind == DpmiLevelException && !exception_left(vm, regs, &next))) {
        return dpmi_lost(dpmi);
    }
    vm->mode = level->mode;
    client_runs(dpmi, vm, level->client);
    while (dpmi->level != level) {
        dpmi_level_drop(dpmi);
    }
    dpmi_level_drop(dpmi);
    if (kind == DpmiLevelReflected) {
        next.eax = regs->eax;
        next.ebx = regs->ebx;
        next.ecx = regs->ecx;
        next.edx = regs->edx;
        next.esi = regs->esi;
        next.edi = regs->edi;
        next.ebp = regs->ebp;
        next.eflags = (next.eflags & ~FLAGS_ANSWERED) | (regs->eflags & FLAGS_ANSWERED);
        dpmi_stub_answers(dpmi, vm, &next);
    } else if (kind == DpmiLevelCalled) {
        next.eflags &= ~(uint32_t) CPU_FLAG_CARRY;
        dpmi_call_returned(vm, &next, regs);
    } else if (kind == DpmiLevelProgram) {
        next.eax = (next.eax & ~DPMI_WORD) | (regs->eax & DPMI_WORD);
        next.eflags = (next.eflags & ~(uint32_t) CPU_FLAG_CARRY) | (regs->eflags & CPU_FLAG_CARRY);
        dpmi_vectors_take(dpmi, vm);
        dpmi_stub_answers(dpmi, vm, &next);
    }
    *regs = next;

    return CpuGoOn;
}

/* Nothing was entered above the newest level: its code goes on. */
static bool level_undo(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    vm->mode = dpmi->level->mode;
    client_runs(dpmi, vm, dpmi->level->client);
    *regs = dpmi->level->regs;
    dpmi_level_drop(dpmi);

    return false;
}

/* The code entered next returns to the ROM, in @p mode, with the stack where it is now. */
static void level_returns(DpmiLevel *level, Vm *vm, GuestRegs *regs, cpu_mode_t mode, uint16_t rom)
{
    vm->mode = mode;
    regs->cs = rom;
    regs->eip = DPMI_AT_RETURN;
    level->returns_in = mode;
    level->ss = regs->ss;
    level->esp = regs->esp;
}

/*
 * Real mode's stack: the area the program gave at its switch, from its top,
 * or on down from wherever real mode's code was interrupted for a handler in
 * protected mode. That code may have moved to a stack of its own, with what
 * the area holds still to be gone back to; or be a child's, which called back.
 */
void dpmi_real_stack(const Dpmi *dpmi, uint16_t *ss_out, uint16_t *sp_out)
{
    const DpmiClient *client = dpmi->client;

    *ss_out = client->area;
    *sp_out = DPMI_REAL_SP;
    for (const DpmiLevel *level = dpmi->level; level != NULL && level != client->under;
         level = level->under) {
        if (level->mode == CpuModeReal) {
            *ss_out = level->regs.ss;
            *sp_out = (uint16_t) (level->regs.esp & DPMI_WORD);
            return;
        }
    }
}

/*
 * A real-mode handler entered from protected mode, with the segment registers
 * the program had at its switch (D3INT); its IRET goes to the ROM.
 */
static bool real_enter(Dpmi *dpmi, Vm *vm, GuestRegs *regs, dpmi_level_t kind, uint16_t segment,
                       uint16_t offset)
{
    const DpmiClient *client = dpmi->client;
    uint16_t ss;
    uint16_t sp;

    dpmi_real_stack(dpmi, &ss, &sp);

    DpmiLevel *level = level_push(dpmi, vm, regs, kind);

    if (level == NULL) {
        return false;
    }
    regs->ds = client->real.ds;
    regs->es = client->real.es;
    regs->fs = client->real.fs;
    regs->gs = client->real.gs;
    regs->ss = ss;
    regs->esp = sp;
    level_returns(level, vm, regs, CpuModeReal, DOS_STUB_SEGMENT);

    /* An area that is no memory takes no frame. */
    return cpu_interrupt_enter(vm, regs, segment, offset) || level_undo(dpmi, vm, regs);
}

cpu_next_t dpmi_reflect(Dpmi *dpmi, Vm *vm, uint8_t vector, GuestRegs *regs)
{
    uint32_t handler = dpmi_real_handler(vm, vector);

    return real_enter(dpmi, vm, regs, DpmiLevelReflected, (uint16_t) (handler >> 16),
                      (uint16_t) (handler & DPMI_WORD))
               ? CpuGoOn
               : dpmi_lost(dpmi);
}

bool dpmi_enter_real(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t segment, uint16_t offset)
{
    return real_enter(dpmi, vm, regs, DpmiLevelInterrupt, segment, offset);
}

/* @p real for the code entered next, which returns to the ROM; false when there is no level. */
static bool called_push(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const GuestRegs *real,
                        dpmi_level_t kind)
{
    DpmiLevel *level = level_push(dpmi, vm, regs, kind);

    if (level == NULL) {
        return false;
    }
    *regs = *real;
    level_returns(level, vm, regs, CpuModeReal, DOS_STUB_SEGMENT);

    return true;
}

bool dpmi_enter_called(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const GuestRegs *real, uint32_t target,
                       dpmi_level_t kind)
{
    if (!called_push(dpmi, vm, regs, real, kind)) {
        return false;
    }

    return cpu_interrupt_enter(vm, regs, (uint16_t) (target >> 16),
                               (uint16_t) (target & DPMI_WORD)) ||
           level_undo(dpmi, vm, regs);
}

/* A far procedure's frame on the stack @p regs are on: the way back, at the mode's own width. */
static bool procedure_enter(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint16_t segment, uint32_t offset)
{
    if (!cpu_push(vm, regs, regs->cs) || !cpu_push(vm, regs, regs->eip)) {
        return level_undo(dpmi, vm, regs);
    }
    regs->cs = segment;
    regs->eip = offset;

    return true;
}

bool dpmi_enter_procedure(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const GuestRegs *real,
                          uint32_t target, dpmi_level_t kind)
{
    return called_push(dpmi, vm, regs, real, kind) &&
           procedure_enter(dpmi, vm, regs, (uint16_t) (target >> 16), target & DPMI_WORD);
}

/*
 * A handler in protected mode runs on the stack the host gives, from its top,
 * and one entered while another runs there goes on down whatever stack the
 * client's code is on (D3INT). Its segment registers are the interrupted
 * code's; where that is real mode's, those @p client had last in protected
 * mode (D3DOS). Only from there is it not the client whose code runs, but one
 * whose callback a child's code came to.
 */
static void handler_stack(const Dpmi *dpmi, const DpmiClient *client, const Vm *vm,
                          GuestRegs *regs)
{
    const DpmiClient *runs = dpmi->client;
    bool here = vm->mode == CpuModeProtected;
    GuestRegs last = {0};
    bool locked = false;

    if (here) {
        last = *regs;
    }
    for (const DpmiLevel *level = dpmi->level; level != NULL; level = level->under) {
        locked = locked || (level->locked && runs == client);
        runs = level->client;
        if (!here && level->mode == CpuModeProtected && runs == client) {
            last = level->regs;
            here = true;
        }
    }
    regs->ds = last.ds;
    regs->es = last.es;
    regs->fs = last.fs;
    regs->gs = last.gs;
    regs->ss = locked && here ? last.ss : client->stack_selector;
    regs->esp = locked && here ? stack_place(vm, last.ss, last.esp) : DPMI_STACK_SIZE;
}

/* @p regs ready for a handler of @p client's, which returns to the ROM; @p kind says how. */
static bool handler_push(Dpmi *dpmi, Vm *vm, GuestRegs *regs, DpmiClient *client,
                         dpmi_level_t kind)
{
    GuestRegs entered = *regs;
    DpmiLevel *level;

    handler_stack(dpmi, client, vm, &entered);
    level = level_push(dpmi, vm, regs, kind);
    if (level == NULL) {
        return false;
    }
    *regs = entered;
    regs->eflags &= DPMI_CLIENT_FLAGS;
    level->locked = true;
    client_runs(dpmi, vm, client);
    level_returns(level, vm, regs, CpuModeProtected, client->rom_selector);

    return true;
}

bool dpmi_enter_handler(Dpmi *dpmi, Vm *vm, GuestRegs *regs, uint8_t vector, uint32_t interrupts)
{
    DpmiAddress handler;

    if (!handler_push(dpmi, vm, regs, dpmi->client, DpmiLevelInterrupt)) {
        return false;
    }
    dpmi_handler_get(dpmi->client, vector, &handler);
    if (!cpu_interrupt_enter(vm, regs, handler.selector, handler.offset)) {
        return level_undo(dpmi, vm, regs);
    }
    regs->eflags |= interrupts;

    return true;
}

/*
 * The mouse's handler is a far procedure there too, with nothing but its way
 * back on the stack, interrupts on, and the driver's words alone in the
 * registers: their upper halves and EBP are 0 (D3DOS).
 */
bool dpmi_enter_mouse(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    DpmiAddress handler;

    if (dpmi->client == NULL || dpmi->client->mouse.selector == 0) {
        return false;
    }
    handler = dpmi->client->mouse;
    if (!handler_push(dpmi, vm, regs, dpmi->client, DpmiLevelInterrupt) ||
        !procedure_enter(dpmi, vm, regs, handler.selector, handler.offset)) {
        return false;
    }
    regs->eax &= DPMI_WORD;
    regs->ebx &= DPMI_WORD;
    regs->ecx &= DPMI_WORD;
    regs->edx &= DPMI_WORD;
    regs->esi &= DPMI_WORD;
    regs->edi &= DPMI_WORD;
    regs->ebp = 0;
    regs->eflags |= CPU_FLAG_INTERRUPT;

    return true;
}

bool dpmi_enter_exception(Dpmi *dpmi, Vm *vm, GuestRegs *regs, DpmiAddress handler,
                          uint32_t error)
{
    uint32_t frame[FrameFields] = {error,     regs->eip, regs->cs, regs->eflags,
                                   regs->esp, regs->ss};

    if (!handler_push(dpmi, vm, regs, dpmi->client, DpmiLevelException)) {
        return false;
    }
    /* A push without room leaves the stack where it is, so the way back finds none either. */
    for (uint32_t room = FRAME_ROOM / (vm->wide ? 4U : 2U); room != 0; room--) {
        (void) cpu_push(vm, regs, 0);
    }
    for (uint32_t at = FrameFields; at != 0; at--) {
        (void) cpu_push(vm, regs, frame[at - 1U]);
    }
    dpmi->level->esp = regs->esp;
    regs->eflags &= ~(uint32_t) (CPU_FLAG_INTERRUPT | CPU_FLAG_TRAP);

    return procedure_enter(dpmi, vm, regs, handler.selector, handler.offset);
}

/*
 * Real mode's code at a callback's address: the procedure has the registers
 * in its block, CS:IP the address itself, which it is to change, and DS:(E)SI
 * at real mode's stack, and it ends by an IRET (D3REAL).
 */
bool dpmi_enter_callback(Dpmi *dpmi, Vm *vm, GuestRegs *regs, const DpmiCallback *callback)
{
    GuestRegs real = *regs;

    real.eip--;
    if (!handler_push(dpmi, vm, regs, callback->client, DpmiLevelCallback)) {
        return false;
    }
    if (!dpmi_describe(vm, callback->stack_selector, (uint32_t) real.ss * PARAGRAPH, SEGMENT_LAST,
                       DPMI_DATA, false) ||
        !dpmi_block_give(vm, callback->block, &real) ||
        !cpu_interrupt_enter(vm, regs, callback->procedure.selector,
                             callback->procedure.offset)) {
        return level_undo(dpmi, vm, regs);
    }
    regs->ds = callback->stack_selector;
    regs->esi = real.esp & DPMI_WORD;
    regs->es = callback->block.selector;
    regs->edi = callback->block.offset;

    return true;
}

/*
 * The raw switch is a jump, and nothing says whether the client comes back by
 * another: the level only keeps where the mode it leaves was, for what the
 * host enters there meanwhile. EBP and the flags go along, FS and GS are
 * cleared (D3REAL).
 */
cpu_next_t dpmi_raw_switch(Dpmi *dpmi, Vm *vm, GuestRegs *regs)
{
    const DpmiLevel *newest = dpmi->level;
    GuestRegs asked = *regs;

    if (newest != NULL && newest->kind == DpmiLevelSwitched && newest->client == dpmi->client) {
        dpmi_level_drop(dpmi);
    } else if (level_push(dpmi, vm, regs, DpmiLevelSwitched) == NULL) {
        return dpmi_lost(dpmi);
    }
    if (vm->mode == CpuModeReal) {
        vm->mode = CpuModeProtected;
        regs->eflags &= DPMI_CLIENT_FLAGS;
    } else {
        vm->mode = CpuModeReal;
    }
    regs->ds = (uint16_t) (asked.eax & DPMI_WORD);
    regs->es = (uint16_t) (asked.ecx & DPMI_WORD);
    regs->ss = (uint16_t) (asked.edx & DPMI_WORD);
    regs->cs = (uint16_t) (asked.esi & DPMI_WORD);
    regs->esp = cpu_offset(vm, asked.ebx);
    regs->eip = cpu_offset(vm, asked.edi);
    regs->fs = 0;
    regs->gs = 0;

    return CpuGoOn;
}
