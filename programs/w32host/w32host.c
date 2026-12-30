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
 * the processor go on in the program: a new thread, a call into the program, and
 * the way back from the kernel. No such beginning ever returns. It runs the
 * program up to where that needs the kernel, and says so. All threads have this
 * image's code and constants in common, and nothing else: what a thread has is
 * in its area.
 *
 * Its accesses are at the program's addresses and with a program's rights, so it
 * lets the program at every page, and the processor refuses what the program may
 * not do. The kernel then has the instruction begun again, with that page named.
 * Only now is it asked what the program may do there, so that a refusal is a
 * fault of the program's own, and what is allowed by then goes on.
 *
 * A DLL of ours that is made for this has some of its functions done here, as
 * native code (native_call.h). The kernel hears nothing of that.
 */
#include "w32host.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "engine.h"
#include "native_call.h"
#include "w32host_call.h"

/* As many instructions as an engine can be asked for: only the scheduler interrupts a program. */
#define STRETCH 0x7FFFFFFFU

#define GENERAL_PROTECTION 13U
#define PAGE_FAULT 14U
#define PAGE_FAULT_WRITE 2U
/* What an INT leaves where its gate is not there: the gate's number, in the interrupt table. */
#define CALL_ERROR ((W32HOST_VECTOR_CALL << 3) | 2U)
#define NATIVE_CALL_ERROR ((NATIVE_CALL_VECTOR << 3) | 2U)
#define INT_SIZE 2U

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
    /* The page that the processor refused last; at first that at 0, where null pointers go. */
    uint32_t refused;
    /* Whether it is native code that the processor would refuse something now. */
    volatile bool is_native;
    CpuDescriptor system[ENTRIES];
} Thread;

_Static_assert(sizeof(Thread) <= W32HOST_THREAD_SIZE, "memory begins behind it");

/*
 * The program's addresses are this process's, so a page that it may use is where
 * it says. What is W32HOST's own the processor would let it have, and there is
 * nothing for a program.
 */
static engine_page_t page(void *context, uint32_t linear, uint8_t **place_out)
{
    const Thread *own = context;

    *place_out = (uint8_t *) (uintptr_t) linear;
    if (linear - W32HOST_BASE < W32HOST_END - W32HOST_BASE) {
        return EnginePageNone;
    }
    if (linear != own->refused) {
        return EnginePageWrite;
    }

    return (engine_page_t) w32host_call(W32HOST_CALL_PAGE, linear);
}

static void make_processor(Thread *own)
{
    const EngineHost host = {NULL, page, own};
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
static void heed(Thread *own, W32HostBlock *block, GuestRegs *regs)
{
    if ((block->told & W32HOST_TOLD_X87) != 0) {
        tiny386_engine.x87_take(own->processor, (const EngineX87 *) block->x87);
    }
    if ((block->told & W32HOST_TOLD_LEFT) != 0) {
        own->refused = block->address & ~(ENGINE_PAGE_SIZE - 1U);
        tiny386_engine.changed(own->processor, block->address, 1);
        tiny386_engine.left(own->processor, regs);
    }
}

/* A fault of the program's, for the kernel, with the x87 for the exception's CONTEXT. */
static void stop(const Thread *own, W32HostBlock *block, const CpuEvent *event)
{
    block->vector = event->vector;
    block->error = event->error;
    block->address = event->address;
    tiny386_engine.x87_give(own->processor, (EngineX87 *) block->x87);
}

/*
 * Whether native code was refused a page, and rightly. The program's instruction
 * for that is the INT which had it run, and the fault is as if that one had done
 * all of it: gone on from, it does all of it again.
 */
static bool is_native_fault(Thread *own, W32HostBlock *block)
{
    bool was_native = own->is_native;
    uint32_t wanted =
        (block->error & PAGE_FAULT_WRITE) != 0 ? W32HOST_PAGE_WRITE : W32HOST_PAGE_READ;

    own->is_native = false;
    if (!was_native || w32host_call(W32HOST_CALL_PAGE, own->refused) >= wanted) {
        return false;
    }
    stop(own, block, &(CpuEvent) {PAGE_FAULT, block->error, block->address});

    return true;
}

/* An INT of a DLL of ours, for a function that is done here. */
static bool is_native_call(Thread *own, const GuestRegs *regs, const CpuEvent *event)
{
    bool is_done;

    if (event->vector != GENERAL_PROTECTION || event->error != NATIVE_CALL_ERROR ||
        regs->edx != NATIVE_CALL_MARK) {
        return false;
    }
    own->is_native = true;
    is_done = w32host_native(regs->eax, (const uint32_t *) (uintptr_t) regs->esp + 1);
    own->is_native = false;

    return is_done;
}

/* The program runs until there is something for the kernel, which the block then says. */
static void run(Thread *own, W32HostBlock *block, GuestRegs *regs)
{
    CpuEvent event;

    for (;;) {
        while (tiny386_engine.run(own->processor, NULL, regs, STRETCH, &event) == EngineRan) {
        }
        if (!is_native_call(own, regs, &event)) {
            break;
        }
        regs->eip += INT_SIZE;
    }
    if (event.vector == GENERAL_PROTECTION && event.error == CALL_ERROR) {
        /* The kernel's gate is open, and the instruction done once it is through it. */
        regs->eip += INT_SIZE;
        block->vector = W32HOST_VECTOR_CALL;
        return;
    }
    stop(own, block, &event);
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
    heed(own, block, regs);
    if (!is_native_fault(own, block)) {
        run(own, block, regs);
    }
    (void) w32host_call(W32HOST_CALL_STOPPED, 0);
    __builtin_trap();
}
