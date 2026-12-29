/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * W32HOST: a Win32 program's code run by an engine (ADR-960). DOSHOST and
 * W16HOST are programs that have a guest; this is an image that the kernel puts
 * into the program's own process, and the program is as it would be without:
 * its DLLs, its stacks and its heaps are where a PC has them, the calls it makes
 * are the kernel's own, and no Windows call is known here.
 *
 * The kernel begins it, with a block (w32host_call.h), wherever it would have
 * the processor begin the program's code: a new thread, and each call into the
 * program, below the one it interrupts. No such beginning ever returns. The
 * thread's end is the kernel's work, and so is the end of a call: the program
 * says of both by calling the kernel. All threads have this image's code and
 * constants in common, and nothing else: what a thread has is in its area.
 */
#include "w32host.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"
#include "w32host_call.h"

/*
 * How many instructions run before the kernel is asked what has changed: another
 * thread can have taken a page away meanwhile. A program that calls it, as they
 * all do, is told then.
 */
#define STRETCH 100000U
#define EVERYWHERE 0xFFFFFFFFU

#define GENERAL_PROTECTION 13U
/* What INT 30h leaves where its gate is not there: the gate's number, in the interrupt table. */
#define CALL_ERROR ((W32HOST_VECTOR_CALL << 3) | 2U)
#define CALL_SIZE 2U

/* The kernel's segments for a program, by the numbers it gives them (kernel/arch/i386/gdt.h). */
#define ENTRY_CODE 3U
#define ENTRY_DATA 4U
#define ENTRY_THREAD 6U
#define ENTRY_BIOS 8U
#define ENTRIES 9U

/* Four gigabytes in pages, for privilege 3 and 32 bits, marked as in use from the start. */
#define FLAT_CODE ((CpuDescriptor) {0x0000FFFFU, 0x00CFFB00U})
#define FLAT_DATA ((CpuDescriptor) {0x0000FFFFU, 0x00CFF300U})
#define BIOS_DATA ((CpuDescriptor) {0x040002FFU, 0x0000F300U})
#define THREAD_DATA_HIGH 0x0040F300U

_Static_assert(sizeof(((W32HostBlock *) NULL)->x87) == sizeof(EngineX87), "both are FNSAVE's");
_Static_assert(offsetof(W32HostBlock, vector) == sizeof(GuestRegs) &&
                   offsetof(W32HostBlock, eip) == offsetof(GuestRegs, eip) &&
                   offsetof(W32HostBlock, gs) == offsetof(GuestRegs, gs),
               "a block begins with an engine's registers");
_Static_assert(W32HOST_PAGE_NONE == (int) EnginePageNone &&
                   W32HOST_PAGE_READ == (int) EnginePageRead &&
                   W32HOST_PAGE_WRITE == (int) EnginePageWrite,
               "the kernel's answers are an engine's");

/* What a thread has, at W32HOST_OWN_AT of its area: the kernel writes the first of it. */
typedef struct
{
    W32HostThread given;
    EngineProcessor *processor;
    CpuDescriptor system[ENTRIES];
} Thread;

_Static_assert(sizeof(Thread) <= W32HOST_THREAD_SIZE, "memory begins behind it");

/* The program's addresses are this process's, so a page that it may use is where it says. */
static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    (void) context;
    *place_out = (uint8_t *) (uintptr_t) linear;

    return (engine_page_t) w32host_call(W32HOST_CALL_PAGE, linear);
}

static void make_processor(Thread *own)
{
    const EngineHost host = {NULL, page, NULL};
    uint32_t block = own->given.thread_block;

    own->system[ENTRY_CODE] = FLAT_CODE;
    own->system[ENTRY_DATA] = FLAT_DATA;
    own->system[ENTRY_BIOS] = BIOS_DATA;
    own->system[ENTRY_THREAD].low = (block << 16) | (own->given.thread_block_size - 1U);
    own->system[ENTRY_THREAD].high =
        (block >> 16 & 0xFFU) | THREAD_DATA_HIGH | (block & 0xFF000000U);
    own->processor = tiny386_engine.make(&host);
    if (own->processor != NULL) {
        tiny386_engine.system(own->processor, own->system, ENTRIES);
    }
}

/* What the kernel said beside the registers, before the program goes on. */
static void heed(const Thread *own, W32HostBlock *block, GuestRegs *regs)
{
    if ((block->told & W32HOST_TOLD_X87) != 0) {
        tiny386_engine.x87_take(own->processor, (const EngineX87 *) block->x87);
    }
    if ((block->told & W32HOST_TOLD_PAGES) != 0) {
        tiny386_engine.changed(own->processor, 0, EVERYWHERE);
    }
    if ((block->told & W32HOST_TOLD_LEFT) != 0) {
        tiny386_engine.left(own->processor, regs);
    }
}

/* The program runs until there is something for the kernel, which the block then says. */
static void run(const Thread *own, W32HostBlock *block, GuestRegs *regs)
{
    CpuEvent event;

    if (tiny386_engine.run(own->processor, NULL, regs, STRETCH, &event) == EngineRan) {
        block->vector = W32HOST_VECTOR_NONE;
        return;
    }
    if (event.vector == GENERAL_PROTECTION && event.error == CALL_ERROR) {
        /* The kernel's gate is open, and the instruction done once it is through it. */
        regs->eip += CALL_SIZE;
        block->vector = W32HOST_VECTOR_CALL;
        block->error = 0;
        return;
    }
    block->vector = event.vector;
    block->error = event.error;
    block->address = event.address;
    tiny386_engine.x87_give(own->processor, (EngineX87 *) block->x87);
}

__attribute__((noreturn)) void w32host_begin(W32HostBlock *block)
{
    Thread *own = w32host_thread();
    GuestRegs *regs = (GuestRegs *) block;

    if (own->processor == NULL) {
        make_processor(own);
    }
    /* Without one nothing can go on, and the kernel hears of a call that there is not. */
    if (own->processor == NULL) {
        (void) w32host_call(0, 0);
    }
    for (;;) {
        heed(own, block, regs);
        run(own, block, regs);
        (void) w32host_call(W32HOST_CALL_STOPPED, (uint32_t) (uintptr_t) block);
    }
}
