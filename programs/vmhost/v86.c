/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "v86.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define SYSCALL_LOW_MEGABYTE 0xF02AU
#define SYSCALL_VM86_RUN 0xF02BU
#define SYSCALL_VM86_RUN_TIMED 0xF02DU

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

/* A static, so above 4 MiB: the kernel copies nothing lower. */
static V86Block block;

/* 0xF02D: the run's deadline in EDX. */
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

static bool inside(uint32_t linear, uint32_t size)
{
    return linear <= CPU_MEMORY_SIZE && size <= CPU_MEMORY_SIZE - linear;
}

static bool read_low(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    (void) vm;
    if (!inside(linear, size)) {
        return false;
    }
    copy_bytes((uint32_t) (uintptr_t) out, linear, size);

    return true;
}

static bool write_low(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    (void) vm;
    if (!inside(linear, size)) {
        return false;
    }
    copy_bytes(linear, (uint32_t) (uintptr_t) bytes, size);

    return true;
}

static cpu_step_t run_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    uint32_t ended;

    block.regs = *regs;
    ended = vm->timed ? private_call_until(SYSCALL_VM86_RUN_TIMED, &block, vm->until)
                      : private_call(SYSCALL_VM86_RUN, &block);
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

static const CpuBackend v86_backend = {.step = run_step, .read = read_low, .write = write_low};

bool v86_start(Vm *vm)
{
    if (private_call(SYSCALL_LOW_MEGABYTE, NULL) != 0) {
        return false;
    }
    vm->backend = &v86_backend;
    vm->backend_context = NULL;

    return true;
}
