/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "v86.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "ldt.h"
#include "protected.h"
#include "win32.h"

#define SYSCALL_LOW_MEGABYTE 0xF02AU
#define SYSCALL_VM86_RUN 0xF02BU
#define SYSCALL_VM86_RUN_TIMED 0xF02DU
#define SYSCALL_PROTECTED_RUN 0xF033U

/* What ended a run (ADR-270). */
#define EVENT_NOT_RUN 0U
#define EVENT_INTERRUPT 1U
#define EVENT_PORT 2U
#define EVENT_HALT 3U
#define EVENT_FAULT 4U
#define EVENT_STOPPED 5U

/* The kernel's block: the guest's registers, then what ended the run. */
typedef struct
{
    GuestRegs regs;
    uint32_t vector;
    uint32_t error;
    uint32_t address;
} V86Block;

_Static_assert(sizeof(V86Block) == 64, "the kernel's block is 64 bytes");

#define DEBUG_EXCEPTION 1U
#define PAGE_FAULT 14U

/*
 * The high memory area (ADR-348): a segment above F000h ends past the
 * megabyte, at FFFF:FFFF the last, and a PC with its A20 line on has memory
 * there. In our address spaces the kernel is. So those bytes are kept in the
 * megabyte itself, HIGH_AREA_MOVED paragraphs down, where nothing of ours is,
 * and an instruction that faults for them runs again with its segments moved.
 *
 * Programs look there to learn whether the line is on: it is when the bytes
 * are not those of the first 64 KiB. So they start as HIGH_AREA_BYTE, which
 * is also what a PC's empty upper memory reads (PROVISIONAL: on Windows 95
 * DOS's own code is there, and no run has looked at it).
 */
#define HIGH_AREA CPU_MEMORY_SIZE
#define HIGH_AREA_SIZE 0xFFF0U
#define HIGH_AREA_MOVED 0x3000U
#define HIGH_AREA_BYTE 0xFFU
#define LAST_SEGMENT_INSIDE 0xF000U

/* A static, so above 4 MiB: the kernel copies nothing lower. */
static V86Block block;

/*
 * The guest's memory past the megabyte: each block a reservation of its own,
 * listed from the newest, so that a copy reaches these and nothing else of
 * the host's own memory.
 */
typedef struct HighBlock HighBlock;

struct HighBlock
{
    HighBlock *next;
    uint32_t linear;
    uint32_t size;
};

static HighBlock *high_blocks;

/* What is left to the rest of the machine: there is no swap file to give it more. */
#define LEFT_TO_OTHERS 8U

/* 0xF02D and 0xF033: the run's deadline in EDX. */
static uint32_t private_call_until(uint32_t id, const void *argument, uint32_t until)
{
    uint32_t answer = id;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(argument), "+d"(until) : : "memory", "cc");

    return answer;
}

static uint32_t private_call(uint32_t id, const void *argument)
{
    uint32_t answer = id;

    __asm__ __volatile__("int $0x30" : "+a"(answer), "+c"(argument) : : "edx", "memory", "cc");

    return answer;
}

/*
 * The megabyte is at linear 0, so a C pointer into it could be a null one:
 * its bytes are copied by address with the string instructions instead.
 */
static void copy_bytes(uint32_t destination, uint32_t source, uint32_t count)
{
    __asm__ __volatile__("cld\n\trep movsb"
                         : "+D"(destination), "+S"(source), "+c"(count)
                         :
                         : "memory", "cc");
}

/* Whether the bytes are the guest's: all in the megabyte, or all in one block past it. */
static bool inside(uint32_t linear, uint32_t size)
{
    if (linear <= CPU_MEMORY_SIZE && size <= CPU_MEMORY_SIZE - linear) {
        return true;
    }
    for (const HighBlock *high = high_blocks; high != NULL; high = high->next) {
        if (linear >= high->linear && linear - high->linear <= high->size &&
            size <= high->size - (linear - high->linear)) {
            return true;
        }
    }

    return false;
}

static bool read_guest(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    (void) vm;
    if (!inside(linear, size)) {
        return false;
    }
    copy_bytes((uint32_t) (uintptr_t) out, linear, size);

    return true;
}

static bool write_guest(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    (void) vm;
    if (!inside(linear, size)) {
        return false;
    }
    copy_bytes(linear, (uint32_t) (uintptr_t) bytes, size);

    return true;
}

/* The run the block asks for: the registers go in and come back in it, its end in @p event. */
static cpu_step_t run_block(uint32_t id, uint32_t until, GuestRegs *regs, CpuEvent *event)
{
    uint32_t ended;

    block.regs = *regs;
    ended = id == SYSCALL_VM86_RUN ? private_call(id, &block)
                                   : private_call_until(id, &block, until);
    *regs = block.regs;
    event->vector = block.vector;
    event->error = block.error;
    event->address = block.address;

    switch (ended) {
    case EVENT_INTERRUPT:
        return CpuStepInterrupt;
    case EVENT_PORT:
        return CpuStepPort;
    case EVENT_HALT:
        return CpuStepHalt;
    case EVENT_FAULT:
        return CpuStepFault;
    case EVENT_STOPPED:
        return CpuStepStopped;
    case EVENT_NOT_RUN:
    default:
        return CpuStepNotRun;
    }
}

/*
 * A DPMI client's code (ADR-337). The kernel hands over each fault as it was
 * raised, and neither takes nor gives the guest's interrupt flag nor the
 * window: both stay here, and what was the host's to do is done and the run
 * goes on.
 */
static cpu_step_t protected_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    bool window = (regs->eflags & CPU_FLAG_WINDOW) != 0;

    for (;;) {
        uint32_t interrupts = regs->eflags & CPU_FLAG_INTERRUPT;
        cpu_step_t step;

        protected_begins(vm, regs);
        step = run_block(SYSCALL_PROTECTED_RUN, vm->until, regs, event);
        regs->eflags =
            (regs->eflags & ~(uint32_t) (CPU_FLAG_INTERRUPT | CPU_FLAG_WINDOW)) | interrupts;
        if (step == CpuStepNotRun || protected_ended(vm, regs, event, window, &step)) {
            return step;
        }
    }
}

/*
 * The next instruction, or one round of a repeated one, with every data
 * segment that reaches the high memory area moved. Whatever ended the run,
 * the registers are the program's again: a segment still moved goes back,
 * and one the instruction loaded stays as it is.
 */
static cpu_step_t moved_step(uint32_t id, uint32_t until, GuestRegs *regs, CpuEvent *event)
{
    uint16_t *const segments[] = {&regs->ds, &regs->es, &regs->fs, &regs->gs};
    uint16_t own[sizeof(segments) / sizeof(segments[0])];
    cpu_step_t step;

    for (uint32_t i = 0; i < sizeof(segments) / sizeof(segments[0]); i++) {
        own[i] = *segments[i];
        if (own[i] > LAST_SEGMENT_INSIDE) {
            *segments[i] = (uint16_t) (own[i] - HIGH_AREA_MOVED);
        }
    }
    regs->eflags |= CPU_FLAG_TRAP;
    step = run_block(id, until, regs, event);
    for (uint32_t i = 0; i < sizeof(segments) / sizeof(segments[0]); i++) {
        if (own[i] > LAST_SEGMENT_INSIDE && *segments[i] == own[i] - HIGH_AREA_MOVED) {
            *segments[i] = own[i];
        }
    }

    return step;
}

static cpu_step_t real_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    uint32_t id = vm->timed ? SYSCALL_VM86_RUN_TIMED : SYSCALL_VM86_RUN;
    uint32_t window = regs->eflags & CPU_FLAG_WINDOW;

    for (;;) {
        cpu_step_t step = run_block(id, vm->until, regs, event);

        if (step != CpuStepFault || event->vector != PAGE_FAULT ||
            event->address - HIGH_AREA >= HIGH_AREA_SIZE) {
            return step;
        }
        /* Code or a stack there faults again, and is the program's fault as it was. */
        step = moved_step(id, vm->until, regs, event);
        if (step != CpuStepFault || event->vector != DEBUG_EXCEPTION) {
            return step;
        }
        regs->eflags |= window;
    }
}

static cpu_step_t run_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    return vm->mode == CpuModeProtected ? protected_step(vm, regs, event)
                                        : real_step(vm, regs, event);
}

static bool memory_reserve(Vm *vm, uint32_t size, uint32_t *linear_out)
{
    HighBlock *high = HeapAlloc(GetProcessHeap(), 0, sizeof(*high));
    void *at;

    (void) vm;
    if (high == NULL) {
        return false;
    }
    at = VirtualAlloc(0, size, MEM_RESERVE, PAGE_READWRITE);
    if (at == 0) {
        HeapFree(GetProcessHeap(), 0, high);
        return false;
    }
    high->linear = (uint32_t) (uintptr_t) at;
    high->size = size;
    high->next = high_blocks;
    high_blocks = high;
    *linear_out = high->linear;

    return true;
}

static bool memory_commit(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;

    return VirtualAlloc((void *) (uintptr_t) linear, size, MEM_COMMIT, PAGE_READWRITE) != 0;
}

static void memory_release(Vm *vm, uint32_t linear)
{
    (void) vm;
    for (HighBlock **link = &high_blocks; *link != NULL; link = &(*link)->next) {
        HighBlock *high = *link;

        if (high->linear == linear) {
            *link = high->next;
            (void) VirtualFree((void *) (uintptr_t) linear, 0, MEM_RELEASE);
            HeapFree(GetProcessHeap(), 0, high);
            return;
        }
    }
}

/* The block's size falls with it: a copy must not reach what is no memory any more. */
static void memory_shrink(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;
    for (HighBlock *high = high_blocks; high != NULL; high = high->next) {
        if (high->linear == linear && size < high->size) {
            (void) VirtualFree((void *) (uintptr_t) (linear + size), high->size - size,
                               MEM_DECOMMIT);
            high->size = size;
            return;
        }
    }
}

/* The megabyte has none: its first byte would be a null pointer. */
static void *host_at(Vm *vm, uint32_t linear, uint32_t size)
{
    (void) vm;

    return linear >= CPU_MEMORY_SIZE && inside(linear, size) ? (void *) (uintptr_t) linear : NULL;
}

static uint32_t memory_free(Vm *vm)
{
    MEMORYSTATUS status;

    (void) vm;
    GlobalMemoryStatus(&status);

    return status.dwAvailPhys - status.dwAvailPhys / LEFT_TO_OTHERS;
}

/* The guest runs on this thread, so its coprocessor is the thread's: neither of these waits. */
static uint16_t coprocessor_status(Vm *vm)
{
    uint16_t status;

    (void) vm;
    __asm__ __volatile__("fnstsw %0" : "=m"(status));

    return status;
}

static void coprocessor_clear(Vm *vm)
{
    (void) vm;
    __asm__ __volatile__("fnclex");
}

static const CpuBackend v86_backend = {.step = run_step,
                                       .read = read_guest,
                                       .write = write_guest,
                                       .segments_set = ldt_set,
                                       .segments_clear = ldt_clear,
                                       .memory_reserve = memory_reserve,
                                       .memory_commit = memory_commit,
                                       .memory_release = memory_release,
                                       .host_at = host_at,
                                       .memory_free = memory_free,
                                       .memory_shrink = memory_shrink,
                                       .coprocessor_status = coprocessor_status,
                                       .coprocessor_clear = coprocessor_clear};

static void fill_bytes(uint32_t linear, uint8_t byte, uint32_t count)
{
    __asm__ __volatile__("cld\n\trep stosb"
                         : "+D"(linear), "+c"(count)
                         : "a"(byte)
                         : "memory", "cc");
}

bool v86_start(Vm *vm)
{
    if (private_call(SYSCALL_LOW_MEGABYTE, NULL) != 0) {
        return false;
    }
    fill_bytes(HIGH_AREA - (HIGH_AREA_MOVED << 4), HIGH_AREA_BYTE, HIGH_AREA_SIZE);
    vm->backend = &v86_backend;
    vm->backend_context = NULL;
    vm->low = true;

    return true;
}
