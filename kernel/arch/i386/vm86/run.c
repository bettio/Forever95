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

uint32_t vm86_run_serve(uint32_t block_address)
{
    Thread *thread = thread_current();
    Vm86Run run = {block_address, process_vm86_low(process_current())};
    Vm86Block block;
    TrapFrameV86 entry;
    uint32_t event = VM86_EVENT_NOT_RUN;

    if (run.low->table.size == 0 || thread->vm86_run != NULL ||
        !process_copy_in(&block, (const void *) (uintptr_t) block_address, sizeof(block))) {
        return VM86_EVENT_NOT_RUN;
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

/*
 * With IOPL 0, INT n, HLT and every port the TSS's map refuses arrive as
 * #GP(0): what the instruction was decides the event, and IP goes past it
 * where the host has nothing to emulate. Any other fault is the host's as
 * it was raised.
 */
static uint32_t event_of(const Vm86Run *run, TrapFrame *frame, Vm86Block *block, uint32_t cr2)
{
    uint8_t bytes[VM86_INSTRUCTION_MAX];
    Vm86Instruction instruction;
    uint32_t linear = ((frame->cs & OFFSET_MASK) << 4) + (frame->eip & OFFSET_MASK);

    block->vector = frame->vector;
    block->error = frame->error_code;
    block->address = cr2;

    if (frame->vector != GENERAL_PROTECTION || frame->error_code != 0 ||
        !vm86_decode(bytes, read_low(run->low, linear, bytes, sizeof(bytes)), &instruction)) {
        return VM86_EVENT_FAULT;
    }

    switch (instruction.op) {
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

void vm86_fault(TrapFrame *frame, uint32_t cr2)
{
    Thread *thread = thread_current();
    const TrapFrameV86 *v86 = (const TrapFrameV86 *) frame;
    Vm86Block block;

    if (thread == NULL || thread->vm86_run == NULL) {
        panic("a virtual-8086 fault outside a run");
    }

    uint32_t event = event_of(thread->vm86_run, frame, &block, cr2);

    block.eax = frame->eax;
    block.ebx = frame->ebx;
    block.ecx = frame->ecx;
    block.edx = frame->edx;
    block.esi = frame->esi;
    block.edi = frame->edi;
    block.ebp = frame->ebp;
    block.esp = frame->user_esp & OFFSET_MASK;
    block.eip = frame->eip;
    block.eflags = frame->eflags & ~TRAP_FRAME_EFLAGS_VM;
    block.cs = (uint16_t) frame->cs;
    block.ss = (uint16_t) frame->user_ss;
    block.ds = (uint16_t) v86->v86_ds;
    block.es = (uint16_t) v86->v86_es;
    block.fs = (uint16_t) v86->v86_fs;
    block.gs = (uint16_t) v86->v86_gs;

    /* A host that gave its block away learns only the event. */
    (void) process_copy_out((void *) (uintptr_t) thread->vm86_run->block_address, &block,
                            sizeof(block));
    thread_return_from_user(event);
}
