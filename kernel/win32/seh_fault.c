/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "seh_fault.h"

#include <stdbool.h>
#include <stdint.h>

#include "abi.h"
#include "fpu.h"
#include "gdt.h"
#include "idt.h"
#include "k32_image.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user_startup.h"

#define PAGE_FAULT_VECTOR 14U
#define PAGE_FAULT_WRITE 0x2U
#define COPROCESSOR_ERROR_VECTOR 16U

/* CR0's low bits as every CONTEXT of a fault has them on Windows 95 (Q132X87): MP and TS. */
#define SEH_CR0_NPX_STATE 0x0000000AU

/*
 * What the dispatch's two arguments, the record and the CONTEXT take below
 * the stack a fault was taken on.
 */
#define FAULT_ARGUMENTS_SIZE 8U
#define FAULT_BLOCK_SIZE (FAULT_ARGUMENTS_SIZE + sizeof(EXCEPTION_RECORD) + sizeof(CONTEXT))

/*
 * The flags the dispatch starts with: the program's, but for tracing, string
 * direction, nesting, resume, alignment checks and virtual-8086 mode, which
 * would get in the dispatch's way; interrupts stay on.
 */
#define EFLAGS_DISPATCH_CLEARED 0x00074500U
#define EFLAGS_INTERRUPTS 0x200U

/* Code that is not flat: a VM host's 16-bit code, or a frame the return refused. */
#define FOREIGN_PARAMETERS 4U

static bool is_flat(const TrapFrame *frame)
{
    return TRAP_FRAME_SELECTOR(frame->cs) == GDT_SELECTOR_USER_CODE &&
           TRAP_FRAME_SELECTOR(frame->user_ss) == GDT_SELECTOR_USER_DATA;
}

/* @p context is the fault's, already filled. */
static void fill_record(EXCEPTION_RECORD *record, const TrapFrame *frame, uint32_t code,
                        uint32_t cr2, const CONTEXT *context)
{
    memset(record, 0, sizeof(*record));
    record->ExceptionCode = code;
    record->ExceptionAddress = (void *) (uintptr_t) frame->eip;

    if (frame->vector == PAGE_FAULT_VECTOR) {
        /* Read or write, and the address (Q100SEH's flp lines). */
        record->NumberParameters = 2;
        record->ExceptionInformation[0] = (frame->error_code & PAGE_FAULT_WRITE) != 0 ? 1U : 0U;
        record->ExceptionInformation[1] = cr2;
    } else if (frame->vector == COPROCESSOR_ERROR_VECTOR) {
        /*
         * One parameter, zero, and the address of the instruction that failed,
         * where the program is at the next one that waited (Q132X87).
         */
        record->NumberParameters = 1;
        record->ExceptionAddress = (void *) (uintptr_t) context->FloatSave.ErrorOffset;
    } else if (code == EXCEPTION_BREAKPOINT) {
        /* One parameter, zero (Q100SEH's flp line for INT 3). */
        record->NumberParameters = 1;
    } else if (code == EXCEPTION_ACCESS_VIOLATION) {
        /*
         * A general protection fault names no address: Windows NT's answer,
         * unmeasured on Windows 95 (PROVISIONAL).
         */
        record->NumberParameters = 2;
        record->ExceptionInformation[1] = 0xFFFFFFFFU;
    }

    /*
     * A VM host needs what the processor raised to serve its 16-bit code: the
     * vector and the error code, as INT 21h's #GP names its gate. Windows 95's
     * records for flat code carry neither, so they stay as measured.
     */
    if (!is_flat(frame)) {
        record->NumberParameters = FOREIGN_PARAMETERS;
        record->ExceptionInformation[2] = frame->vector;
        record->ExceptionInformation[3] = frame->error_code;
    }
}

static void fill_context(CONTEXT *context, const TrapFrame *frame)
{
    FpuState state;

    memset(context, 0, sizeof(*context));
    context->ContextFlags = SEH_CONTEXT_RAISED;

    /* FNSAVE leaves the unit initialised, so the state goes straight back. */
    fpu_save(&state);
    fpu_restore(&state);
    memcpy(&context->FloatSave, state.bytes, FPU_STATE_SIZE);
    context->FloatSave.Cr0NpxState = SEH_CR0_NPX_STATE;

    context->SegGs = TRAP_FRAME_SELECTOR(frame->gs);
    context->SegFs = TRAP_FRAME_SELECTOR(frame->fs);
    context->SegEs = TRAP_FRAME_SELECTOR(frame->es);
    context->SegDs = TRAP_FRAME_SELECTOR(frame->ds);
    context->Edi = frame->edi;
    context->Esi = frame->esi;
    context->Ebx = frame->ebx;
    context->Edx = frame->edx;
    context->Ecx = frame->ecx;
    context->Eax = frame->eax;
    context->Ebp = frame->ebp;
    context->Eip = frame->eip;
    context->SegCs = TRAP_FRAME_SELECTOR(frame->cs);
    context->EFlags = frame->eflags;
    context->Esp = frame->user_esp;
    context->SegSs = TRAP_FRAME_SELECTOR(frame->user_ss);
}

/*
 * The flat stack the thread block names for a fault taken elsewhere. The word
 * is the program's to write, so it is held to the stack the kernel made for
 * the thread, by the kernel's own record of it, room for the block included.
 */
static bool named_stack(uint32_t *below)
{
    Thread *thread = thread_current();
    uint32_t named;

    if (thread == NULL || thread->tib == 0 ||
        !process_copy_in(&named,
                         (const void *) (uintptr_t) (thread->tib + THREAD_FLAT_STACK_OFFSET),
                         sizeof(named)) ||
        named < thread->stack_base + (uint32_t) FAULT_BLOCK_SIZE ||
        named > thread->stack_base + thread->stack_size) {
        return false;
    }

    *below = named;

    return true;
}

bool seh_fault_deliver(TrapFrame *frame, uint32_t code, uint32_t cr2, uint32_t *record_address)
{
    EXCEPTION_RECORD record;
    CONTEXT context;
    uint32_t arguments[2];
    /* Below the stack pointer, which nothing else uses: interrupts take the kernel's stack. */
    uint32_t below = frame->user_esp;

    if (!is_flat(frame) && !named_stack(&below)) {
        return false;
    }

    fill_context(&context, frame);
    fill_record(&record, frame, code, cr2, &context);

    uint32_t top = (below - (uint32_t) FAULT_BLOCK_SIZE) & ~3U;
    uint32_t record_at = top + FAULT_ARGUMENTS_SIZE;
    uint32_t context_at = record_at + (uint32_t) sizeof(record);

    arguments[0] = record_at;
    arguments[1] = context_at;
    if (top >= below || !process_copy_out((void *) (uintptr_t) top, arguments, sizeof(arguments)) ||
        !process_copy_out((void *) (uintptr_t) record_at, &record, sizeof(record)) ||
        !process_copy_out((void *) (uintptr_t) context_at, &context, sizeof(context))) {
        return false;
    }

    frame->eip = k32_image_user_code_address(USER_STARTUP_FAULT);
    frame->cs = GDT_SELECTOR_USER_CODE;
    frame->user_ss = GDT_SELECTOR_USER_DATA;
    frame->ds = GDT_SELECTOR_USER_DATA;
    frame->es = GDT_SELECTOR_USER_DATA;
    frame->gs = GDT_SELECTOR_USER_DATA;
    frame->fs = GDT_SELECTOR_THREAD_DATA;
    frame->user_esp = top;
    frame->eflags = (frame->eflags & ~EFLAGS_DISPATCH_CLEARED) | EFLAGS_INTERRUPTS;
    *record_address = record_at;

    return true;
}
