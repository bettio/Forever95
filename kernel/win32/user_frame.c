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

#ifdef CONFIG_GUI
#include "ldt_table.h"
#endif

/*
 * The flags a program may set: the arithmetic ones, TF, DF, AC and ID. IF
 * stays on and IOPL at 0, as for every program, and NT, RF and the
 * virtual-8086 flags mean nothing for a flat frame.
 */
#define EFLAGS_PROGRAM 0x00240DD5U
#define EFLAGS_INTERRUPTS 0x200U
#define EFLAGS_ALWAYS_ONE 0x2U

/* A selector of the process's own table rather than the GDT's, and the privilege it asks. */
#define SELECTOR_LOCAL 0x4U
#define SELECTOR_RPL_3 0x3U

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

#ifdef CONFIG_GUI
/* The entry an LDT selector names in the running process's table, as the processor will read it. */
static bool local_descriptor(uint32_t selector, LdtDescriptor *descriptor)
{
    Thread *thread = thread_current();

    return thread != NULL && thread->process != NULL &&
           ldt_table_find(process_ldt(thread->process), selector, descriptor);
}
#endif

static bool returnable_data(uint32_t slot)
{
    uint32_t selector = TRAP_FRAME_SELECTOR(slot);

    if ((selector & SELECTOR_LOCAL) != 0) {
#ifdef CONFIG_GUI
        LdtDescriptor descriptor;

        return local_descriptor(selector, &descriptor) && ldt_data_loadable(descriptor);
#else
        return false;
#endif
    }

    return (selector & ~3U) == 0 || selector == GDT_SELECTOR_USER_CODE ||
           selector == GDT_SELECTOR_USER_DATA || selector == GDT_SELECTOR_THREAD_DATA;
}

/*
 * Whether the return would fault on CS, and with which error code. A table
 * holds only present descriptors (ldt_check), so what the processor would
 * raise is #GP: on the selector, or with 0 for an EIP past CS's limit.
 */
static bool code_refused(const TrapFrame *frame, uint32_t *error_code)
{
    uint32_t selector = TRAP_FRAME_SELECTOR(frame->cs);

    *error_code = selector & ~3U;
    if ((selector & SELECTOR_LOCAL) == 0) {
        return selector != GDT_SELECTOR_USER_CODE;
    }

#ifdef CONFIG_GUI
    LdtDescriptor descriptor;

    if ((selector & 3U) != SELECTOR_RPL_3 || !local_descriptor(selector, &descriptor) ||
        !ldt_code_loadable(descriptor, 0)) {
        return true;
    }
    if (!ldt_code_loadable(descriptor, frame->eip)) {
        *error_code = 0;
        return true;
    }

    return false;
#else
    return true;
#endif
}

static bool stack_refused(const TrapFrame *frame, uint32_t *error_code)
{
    uint32_t selector = TRAP_FRAME_SELECTOR(frame->user_ss);

    *error_code = selector & ~3U;
    if ((selector & SELECTOR_LOCAL) == 0) {
        return selector != GDT_SELECTOR_USER_DATA;
    }

#ifdef CONFIG_GUI
    LdtDescriptor descriptor;

    return (selector & 3U) != SELECTOR_RPL_3 || !local_descriptor(selector, &descriptor) ||
           !ldt_stack_loadable(descriptor);
#else
    return true;
#endif
}

bool user_frame_returnable(TrapFrame *frame, uint32_t *error_code_out)
{
    /* The IRET loads a virtual-8086 frame's segments as paragraphs, which cannot fault. */
    if (trap_frame_from_v86(frame)) {
        return true;
    }

    uint32_t *const data[] = {&frame->ds, &frame->es, &frame->fs, &frame->gs};

    for (uint32_t index = 0; index < sizeof(data) / sizeof(data[0]); index++) {
        if (!returnable_data(*data[index])) {
            *data[index] = 0;
        }
    }

    return !code_refused(frame, error_code_out) && !stack_refused(frame, error_code_out);
}

void user_frame_refuse(TrapFrame *frame, uint32_t error_code)
{
    /* What the processor raises at the return, in the program instead. */
    frame->vector = IDT_VECTOR_GENERAL_PROTECTION;
    frame->error_code = error_code;
    process_fault(frame, 0);
}
