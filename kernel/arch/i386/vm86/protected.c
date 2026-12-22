/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Protected-mode code as a VM host's guest (ADR-334). At privilege 3 with
 * IOPL 0 the processor itself refuses what is the host's to do, so nothing is
 * decoded here: a software interrupt, a port, CLI, STI and HLT end the run as
 * the general protection fault they raise, at the instruction, like every
 * other fault. What tells them apart is the host's to read.
 *
 * The guest's interrupt flag is not kept here either. The real one is on the
 * whole time, and POPF and IRET change neither.
 */
#include "protected.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "block.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user_frame.h"
#include "user_startup.h"

/* The flags a run keeps: the arithmetic ones, TF, DF, NT, AC and ID. */
#define EFLAGS_KEPT 0x00244DD5U
#define EFLAGS_INTERRUPTS 0x200U
#define EFLAGS_ALWAYS_ONE 0x2U

static void give_block(uint32_t address, const Vm86Block *block)
{
    /* A host that gave its block away learns only the event. */
    (void) process_copy_out((void *) (uintptr_t) address, block, sizeof(*block));
}

static void frame_of(const Vm86Block *block, TrapFrame *frame)
{
    memset(frame, 0, sizeof(*frame));
    frame->eax = block->eax;
    frame->ebx = block->ebx;
    frame->ecx = block->ecx;
    frame->edx = block->edx;
    frame->esi = block->esi;
    frame->edi = block->edi;
    frame->ebp = block->ebp;
    frame->eip = block->eip;
    frame->eflags = (block->eflags & EFLAGS_KEPT) | EFLAGS_INTERRUPTS | EFLAGS_ALWAYS_ONE;
    frame->user_esp = block->esp;
    frame->cs = block->cs;
    frame->user_ss = block->ss;
    frame->ds = block->ds;
    frame->es = block->es;
    frame->fs = block->fs;
    frame->gs = block->gs;
}

uint32_t vm86_protected_serve(uint32_t block_address, uint32_t until)
{
    Thread *thread = thread_current();
    Vm86Run run = {.block_address = block_address,
                   .timed = true,
                   .until = until,
                   .protected_mode = true,
                   .depth = thread->user_call_depth + 1U};
    Vm86Block block;
    TrapFrame frame;
    UserFrameFault refused;
    uint32_t event = VM86_EVENT_NOT_RUN;

    if (thread->vm86_run != NULL ||
        !process_copy_in(&block, (const void *) (uintptr_t) block_address, sizeof(block))) {
        return VM86_EVENT_NOT_RUN;
    }

    /* A deadline already past ends the run before its first instruction. */
    if (vm86_deadline_passed(&run)) {
        block.vector = VM86_STOPPED_DEADLINE;
        block.error = 0;
        block.address = 0;
        give_block(block_address, &block);
        return VM86_EVENT_STOPPED;
    }

    /* So does a CS or SS the guest cannot run with, as the fault loading it raises. */
    frame_of(&block, &frame);
    if (!user_frame_returnable(&frame, &refused)) {
        block.vector = refused.vector;
        block.error = refused.error_code;
        block.address = 0;
        give_block(block_address, &block);
        return VM86_EVENT_FAULT;
    }

    thread->vm86_run = &run;
    if (!thread_enter_user(&frame, sizeof(frame), &event)) {
        event = VM86_EVENT_NOT_RUN;
    }
    thread->vm86_run = NULL;

    return event;
}

bool vm86_protected_running(void)
{
    const Thread *thread = thread_current();

    return thread != NULL && thread->vm86_run != NULL && thread->vm86_run->protected_mode &&
           thread->user_call_depth == thread->vm86_run->depth;
}

bool vm86_protected_due(void)
{
    return vm86_protected_running() && vm86_deadline_passed(thread_current()->vm86_run);
}

/* The registers as the run left them go back to the host's block, with what ended it. */
__attribute__((noreturn)) static void end_run(const TrapFrame *frame, uint32_t event,
                                              uint32_t vector, uint32_t error, uint32_t address)
{
    Vm86Block block = {.eax = frame->eax,
                       .ebx = frame->ebx,
                       .ecx = frame->ecx,
                       .edx = frame->edx,
                       .esi = frame->esi,
                       .edi = frame->edi,
                       .ebp = frame->ebp,
                       .esp = frame->user_esp,
                       .eip = frame->eip,
                       .eflags = frame->eflags & EFLAGS_KEPT,
                       .cs = (uint16_t) frame->cs,
                       .ss = (uint16_t) frame->user_ss,
                       .ds = (uint16_t) frame->ds,
                       .es = (uint16_t) frame->es,
                       .fs = (uint16_t) frame->fs,
                       .gs = (uint16_t) frame->gs,
                       .vector = vector,
                       .error = error,
                       .address = address};

    give_block(thread_current()->vm86_run->block_address, &block);
    thread_return_from_user(event);
}

__attribute__((noreturn)) void vm86_protected_fault(const TrapFrame *frame, uint32_t cr2)
{
    end_run(frame, VM86_EVENT_FAULT, frame->vector, frame->error_code, cr2);
}

__attribute__((noreturn)) void vm86_protected_stop(const TrapFrame *frame)
{
    end_run(frame, VM86_EVENT_STOPPED, VM86_STOPPED_DEADLINE, 0, 0);
}
