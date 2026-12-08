/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user_frame.h"

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "fpu.h"
#include "gdt.h"
#include "idt.h"
#include "libk.h"
#include "process.h"
#include "thread.h"

/*
 * The flags a program may set: the arithmetic ones, TF, DF, AC and ID. IF
 * stays on and IOPL at 0, as for every program, and NT, RF and the
 * virtual-8086 flags mean nothing for a flat frame.
 */
#define EFLAGS_PROGRAM 0x00240DD5U
#define EFLAGS_INTERRUPTS 0x200U
#define EFLAGS_ALWAYS_ONE 0x2U

void user_frame_continue(TrapFrame *frame, uint32_t context_address)
{
    CONTEXT context;

    if (!process_copy_in(&context, (const void *) (uintptr_t) context_address, sizeof(context))) {
        process_abort("continue context");
    }

    /* Whatever fault was delivered last has been dealt with. */
    thread_current()->fault_record = 0;

    frame->edi = context.Edi;
    frame->esi = context.Esi;
    frame->ebx = context.Ebx;
    frame->edx = context.Edx;
    frame->ecx = context.Ecx;
    frame->eax = context.Eax;
    frame->ebp = context.Ebp;
    frame->eip = context.Eip;
    frame->cs = context.SegCs | 3U;
    frame->eflags = (context.EFlags & EFLAGS_PROGRAM) | EFLAGS_INTERRUPTS | EFLAGS_ALWAYS_ONE;
    frame->user_esp = context.Esp;
    frame->user_ss = context.SegSs | 3U;
    frame->ds = context.SegDs;
    frame->es = context.SegEs;
    frame->fs = context.SegFs;
    frame->gs = context.SegGs;

    /*
     * FNSAVE first: it drops whatever the unit holds without waiting, so an
     * exception pending there cannot fire in ring 0 at the FRSTOR.
     */
    if ((context.ContextFlags & CONTEXT_FLOATING_POINT) == CONTEXT_FLOATING_POINT) {
        FpuState dropped;
        FpuState state;

        fpu_save(&dropped);
        memcpy(state.bytes, &context.FloatSave, FPU_STATE_SIZE);
        fpu_restore(&state);
    }
}

static bool returnable_data(uint32_t slot)
{
    uint32_t selector = TRAP_FRAME_SELECTOR(slot);

    return (selector & ~3U) == 0 || selector == GDT_SELECTOR_USER_CODE ||
           selector == GDT_SELECTOR_USER_DATA || selector == GDT_SELECTOR_THREAD_DATA;
}

void user_frame_check(TrapFrame *frame)
{
    uint32_t *const data[] = {&frame->ds, &frame->es, &frame->fs, &frame->gs};

    for (uint32_t index = 0; index < sizeof(data) / sizeof(data[0]); index++) {
        if (!returnable_data(*data[index])) {
            *data[index] = 0;
        }
    }

    uint32_t refused;

    if (TRAP_FRAME_SELECTOR(frame->cs) != GDT_SELECTOR_USER_CODE) {
        refused = frame->cs;
    } else if (TRAP_FRAME_SELECTOR(frame->user_ss) != GDT_SELECTOR_USER_DATA) {
        refused = frame->user_ss;
    } else {
        return;
    }

    /* What the processor raises for the selector at the return, in the program instead. */
    frame->vector = IDT_VECTOR_GENERAL_PROTECTION;
    frame->error_code = TRAP_FRAME_SELECTOR(refused) & ~3U;
    process_fault(frame, 0);
}
