/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "run.h"

#include <stdbool.h>
#include <stdint.h>

#include "decode.h"
#include "libk.h"
#include "low.h"
#include "panic.h"
#include "physmap.h"
#include "process.h"
#include "scheduler.h"
#include "thread.h"
#include "user_startup.h"

/* The host's block (SYSCALL_VM86_RUN): GuestRegs, then what ended the run. */
typedef struct
{
    uint32_t eax, ebx, ecx, edx, esi, edi, ebp, esp, eip, eflags;
    uint16_t cs, ss, ds, es, fs, gs;
    uint32_t vector;
    uint32_t error;
    uint32_t address;
} Vm86Block;

_Static_assert(sizeof(Vm86Block) == 64, "the host's block is 64 bytes");

struct Vm86Run
{
    uint32_t block_address;
    const Vm86Low *low;
    /* The guest's interrupt flag: the real one stays on. */
    bool interrupts;
    /* The guest's NT: in the real flags it would make the kernel's own IRET a task return. */
    bool nested;
    /* SYSCALL_VM86_RUN_TIMED's deadline, on GetTickCount's clock. */
    bool timed;
    uint32_t until;
    /* Whether the host asked to hear the guest turn its interrupts on (VM86_EFLAGS_WINDOW). */
    bool window;
    /* An STI turned them on: the run ends after one more instruction, the real TF set for it. */
    bool shadow;
};

/*
 * The flags real-mode code keeps: the arithmetic ones and DF. IF is on and
 * IOPL 0 whatever it asks, so that the monitor sees every CLI, STI, port and
 * software interrupt, and the timer still takes the processor back.
 */
#define EFLAGS_GUEST 0x00000CD5U
#define EFLAGS_INTERRUPTS 0x200U
#define EFLAGS_ALWAYS_ONE 0x2U
#define GENERAL_PROTECTION 13U
#define OFFSET_MASK 0xFFFFU
#define EFLAGS_IOPL 0x3000U
#define EFLAGS_RESUME 0x10000U
#define EFLAGS_TRAP 0x100U
#define EFLAGS_NESTED 0x4000U
#define DEBUG_VECTOR 1U
/* GetTickCount's step. */
#define MILLISECONDS_PER_TICK 10U

/* What ends no run: the monitor did the instruction itself. */
#define EMULATED 0xFFFFFFFFU

/* Whether a timed run's deadline has come, the tick count read as GetTickCount reads it. */
static bool deadline_passed(const Vm86Run *run)
{
    uint32_t now = scheduler_ticks() * MILLISECONDS_PER_TICK;

    return run->timed && (int32_t) (now - run->until) >= 0;
}

/* The flags the host gets back: the guest's IF and NT, none of the monitor's own. */
static uint32_t given_flags(const Vm86Run *run, uint32_t eflags)
{
    uint32_t flags = eflags & ~(TRAP_FRAME_EFLAGS_VM | EFLAGS_INTERRUPTS | EFLAGS_TRAP);

    if (run->interrupts) {
        flags |= EFLAGS_INTERRUPTS;
    }
    if (run->nested) {
        flags |= EFLAGS_NESTED;
    }

    return flags;
}

uint32_t vm86_run_serve(uint32_t block_address, bool timed, uint32_t until)
{
    Thread *thread = thread_current();
    Vm86Run run = {.block_address = block_address,
                   .low = process_vm86_low(process_current()),
                   .timed = timed,
                   .until = until};
    Vm86Block block;
    TrapFrameV86 entry;
    uint32_t event = VM86_EVENT_NOT_RUN;

    if (run.low->table.size == 0 || thread->vm86_run != NULL ||
        !process_copy_in(&block, (const void *) (uintptr_t) block_address, sizeof(block))) {
        return VM86_EVENT_NOT_RUN;
    }
    run.interrupts = (block.eflags & EFLAGS_INTERRUPTS) != 0;
    run.nested = (block.eflags & EFLAGS_NESTED) != 0;
    run.window = timed && (block.eflags & VM86_EFLAGS_WINDOW) != 0;

    /* A deadline already past ends the run before its first instruction. */
    if (deadline_passed(&run)) {
        block.eflags = given_flags(&run, block.eflags & ~VM86_EFLAGS_WINDOW);
        block.vector = VM86_STOPPED_DEADLINE;
        block.error = 0;
        block.address = 0;
        (void) process_copy_out((void *) (uintptr_t) block_address, &block, sizeof(block));
        return VM86_EVENT_STOPPED;
    }

    /* The protected-mode selectors stay null: the IRET takes the guest's from past them. */
    memset(&entry, 0, sizeof(entry));
    entry.frame.eax = block.eax;
    entry.frame.ebx = block.ebx;
    entry.frame.ecx = block.ecx;
    entry.frame.edx = block.edx;
    entry.frame.esi = block.esi;
    entry.frame.edi = block.edi;
    entry.frame.ebp = block.ebp;
    entry.frame.eip = block.eip & OFFSET_MASK;
    entry.frame.cs = block.cs;
    entry.frame.eflags = (block.eflags & EFLAGS_GUEST) | TRAP_FRAME_EFLAGS_VM | EFLAGS_INTERRUPTS |
                         EFLAGS_ALWAYS_ONE;
    entry.frame.user_esp = block.esp & OFFSET_MASK;
    entry.frame.user_ss = block.ss;
    entry.v86_es = block.es;
    entry.v86_ds = block.ds;
    entry.v86_fs = block.fs;
    entry.v86_gs = block.gs;

    thread->vm86_run = &run;
    if (!thread_enter_user(&entry.frame, sizeof(entry), &event)) {
        event = VM86_EVENT_NOT_RUN;
    }
    thread->vm86_run = NULL;

    return event;
}

/* The bytes at a linear address of the megabyte, as many as lie inside it. */
static uint32_t read_low(const Vm86Low *low, uint32_t linear, uint8_t *out, uint32_t count)
{
    const uint8_t *memory = phys_to_virt(low->memory.base);
    uint32_t got = 0;

    while (got < count && linear + got < VM86_LOW_SIZE) {
        out[got] = memory[linear + got];
        got++;
    }

    return got;
}

/* The guest's stack at SP, inside the megabyte, or NULL. */
static uint8_t *stack_at(const Vm86Run *run, const TrapFrame *frame, uint32_t sp, uint32_t size)
{
    uint32_t linear = ((frame->user_ss & OFFSET_MASK) << 4) + (sp & OFFSET_MASK);

    if (linear + size > VM86_LOW_SIZE) {
        return NULL;
    }

    return (uint8_t *) phys_to_virt(run->low->memory.base) + linear;
}

static bool push(const Vm86Run *run, const TrapFrame *frame, uint32_t *sp, uint32_t value,
                 uint32_t size)
{
    uint32_t below = (*sp - size) & OFFSET_MASK;
    uint8_t *at = stack_at(run, frame, below, size);

    if (at == NULL) {
        return false;
    }
    memcpy(at, &value, size);
    *sp = below;

    return true;
}

static bool pop(const Vm86Run *run, const TrapFrame *frame, uint32_t *sp, uint32_t *value,
                uint32_t size)
{
    const uint8_t *at = stack_at(run, frame, *sp, size);

    if (at == NULL) {
        return false;
    }
    *value = 0;
    memcpy(value, at, size);
    *sp = (*sp + size) & OFFSET_MASK;

    return true;
}

/*
 * What PUSHF shows: the guest's own interrupt flag, no VM or RF, and IOPL 3,
 * so that a program that tests IOPL finds it may use CLI and STI
 * (PROVISIONAL: B8 measures a DOS program's PUSHF on Windows 95).
 */
static uint32_t shown_flags(const Vm86Run *run, uint32_t eflags)
{
    uint32_t flags =
        (eflags & ~(EFLAGS_INTERRUPTS | TRAP_FRAME_EFLAGS_VM | EFLAGS_RESUME | EFLAGS_TRAP)) |
        EFLAGS_IOPL;

    if (run->nested) {
        flags |= EFLAGS_NESTED;
    }

    return run->interrupts ? flags | EFLAGS_INTERRUPTS : flags;
}

static void take_flags(Vm86Run *run, TrapFrame *frame, uint32_t flags)
{
    run->interrupts = (flags & EFLAGS_INTERRUPTS) != 0;
    run->nested = (flags & EFLAGS_NESTED) != 0;
    frame->eflags = (frame->eflags & ~EFLAGS_GUEST) | (flags & EFLAGS_GUEST);
}

/*
 * CLI, STI, PUSHF, POPF and IRET, done here against the guest's stack, the
 * interrupt flag the guest's own; false, and nothing changed, for a stack
 * outside the megabyte. *turned_on_out says whether the guest's interrupts
 * went from off to on.
 */
static bool emulate(Vm86Run *run, TrapFrame *frame, const Vm86Instruction *instruction,
                    bool *turned_on_out)
{
    bool was_on = run->interrupts;

    uint32_t size = instruction->operand32 ? 4U : 2U;
    uint32_t sp = frame->user_esp & OFFSET_MASK;
    uint32_t ip = (frame->eip + instruction->length) & OFFSET_MASK;
    uint32_t cs = frame->cs;
    uint32_t flags = 0;
    bool done;

    switch (instruction->op) {
    case Vm86OpCli:
    case Vm86OpSti:
        run->interrupts = instruction->op == Vm86OpSti;
        done = true;
        break;
    case Vm86OpPushf:
        done = push(run, frame, &sp, shown_flags(run, frame->eflags), size);
        break;
    case Vm86OpPopf:
        done = pop(run, frame, &sp, &flags, size);
        if (done) {
            take_flags(run, frame, flags);
        }
        break;
    case Vm86OpIret:
        done = pop(run, frame, &sp, &ip, size) && pop(run, frame, &sp, &cs, size) &&
               pop(run, frame, &sp, &flags, size);
        if (done) {
            take_flags(run, frame, flags);
        }
        break;
    default:
        done = false;
        break;
    }
    if (done) {
        frame->eip = ip & OFFSET_MASK;
        frame->cs = cs & OFFSET_MASK;
        frame->user_esp = (frame->user_esp & ~OFFSET_MASK) | sp;
    }
    *turned_on_out = done && !was_on && run->interrupts;

    return done;
}

/*
 * INT 3 and INTO are not refused by IOPL: they reach the IDT, whose gates for
 * them have DPL 0, and arrive as #GP with the gate's selector, vector * 8 + 2.
 */
static bool refused_by_gate(const TrapFrame *frame, const Vm86Instruction *instruction)
{
    return instruction->op == Vm86OpInterrupt &&
           frame->error_code == ((uint32_t) instruction->vector << 3) + 2U;
}

/*
 * With IOPL 0, INT n, HLT, every port the TSS's map refuses, and what would
 * touch the interrupt flag arrive as #GP(0), and INT 3 and INTO as the #GP of
 * their gates: what the instruction was decides the event, and IP goes past
 * it where the host has nothing to emulate; the flag's are done here. Any
 * other fault is the host's as it was raised.
 */
static uint32_t event_of(Vm86Run *run, TrapFrame *frame, Vm86Block *block, uint32_t cr2)
{
    uint8_t bytes[VM86_INSTRUCTION_MAX];
    Vm86Instruction instruction;
    uint32_t linear = ((frame->cs & OFFSET_MASK) << 4) + (frame->eip & OFFSET_MASK);
    bool after_sti = run->shadow;
    bool turned_on = false;

    block->vector = frame->vector;
    block->error = frame->error_code;
    block->address = cr2;

    /*
     * The instruction after an STI that turned the guest's interrupts on has
     * run, or faulted, and they would be taken now, as a processor takes them
     * one instruction after STI (D1BIOS: none between STI and a CLI).
     */
    if (after_sti) {
        run->shadow = false;
        frame->eflags &= ~EFLAGS_TRAP;
        if (frame->vector == DEBUG_VECTOR) {
            block->vector = VM86_STOPPED_WINDOW;
            return VM86_EVENT_STOPPED;
        }
    }

    if (frame->vector != GENERAL_PROTECTION ||
        !vm86_decode(bytes, read_low(run->low, linear, bytes, sizeof(bytes)), &instruction) ||
        (frame->error_code != 0 && !refused_by_gate(frame, &instruction))) {
        return VM86_EVENT_FAULT;
    }

    switch (instruction.op) {
    case Vm86OpCli:
    case Vm86OpSti:
    case Vm86OpPushf:
    case Vm86OpPopf:
    case Vm86OpIret:
        if (!emulate(run, frame, &instruction, &turned_on)) {
            return VM86_EVENT_FAULT;
        }
        if (run->window && turned_on && instruction.op == Vm86OpSti) {
            run->shadow = true;
            frame->eflags |= EFLAGS_TRAP;
            return EMULATED;
        }
        if (run->window && (turned_on || (after_sti && run->interrupts))) {
            block->vector = VM86_STOPPED_WINDOW;
            return VM86_EVENT_STOPPED;
        }
        return EMULATED;
    case Vm86OpInterrupt:
        block->vector = instruction.vector;
        frame->eip = (frame->eip + instruction.length) & OFFSET_MASK;
        return VM86_EVENT_INTERRUPT;
    case Vm86OpHalt:
        frame->eip = (frame->eip + instruction.length) & OFFSET_MASK;
        return VM86_EVENT_HALT;
    case Vm86OpPort:
        block->address = instruction.port_in_dx ? frame->edx & OFFSET_MASK : instruction.port;
        return VM86_EVENT_PORT;
    default:
        return VM86_EVENT_FAULT;
    }
}

/* The run ends with @p event: the registers as it left them go back to the host's block. */
static void end_run(Vm86Run *run, TrapFrame *frame, Vm86Block *block, uint32_t event)
{
    const TrapFrameV86 *v86 = (const TrapFrameV86 *) frame;
    Vm86Block *given = block;

    given->eax = frame->eax;
    given->ebx = frame->ebx;
    given->ecx = frame->ecx;
    given->edx = frame->edx;
    given->esi = frame->esi;
    given->edi = frame->edi;
    given->ebp = frame->ebp;
    given->esp = frame->user_esp & OFFSET_MASK;
    given->eip = frame->eip;
    given->eflags = given_flags(run, frame->eflags);
    given->cs = (uint16_t) frame->cs;
    given->ss = (uint16_t) frame->user_ss;
    given->ds = (uint16_t) v86->v86_ds;
    given->es = (uint16_t) v86->v86_es;
    given->fs = (uint16_t) v86->v86_fs;
    given->gs = (uint16_t) v86->v86_gs;

    /* A host that gave its block away learns only the event. */
    (void) process_copy_out((void *) (uintptr_t) run->block_address, given, sizeof(*given));
    thread_return_from_user(event);
}

void vm86_fault(TrapFrame *frame, uint32_t cr2)
{
    Thread *thread = thread_current();
    Vm86Block block;

    if (thread == NULL || thread->vm86_run == NULL) {
        panic("a virtual-8086 fault outside a run");
    }

    uint32_t event = event_of(thread->vm86_run, frame, &block, cr2);

    if (event != EMULATED) {
        end_run(thread->vm86_run, frame, &block, event);
    }
}

/*
 * Every return to the guest, after a tick or an instruction the monitor did:
 * a timed run past its deadline ends here, IP at the next instruction. While
 * an STI's shadow is pending the instruction after it runs first.
 */
void vm86_return(TrapFrame *frame)
{
    Thread *thread = thread_current();
    Vm86Run *run = thread != NULL ? thread->vm86_run : NULL;
    Vm86Block block;

    if (run == NULL || run->shadow || !deadline_passed(run)) {
        return;
    }
    block.vector = VM86_STOPPED_DEADLINE;
    block.error = 0;
    block.address = 0;
    end_run(run, frame, &block, VM86_EVENT_STOPPED);
}
