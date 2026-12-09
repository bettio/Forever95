/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cpu.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define OFFSET_MASK 0xFFFFU

bool cpu_linear(uint16_t segment, uint32_t offset, uint32_t size, uint32_t *linear_out)
{
    uint32_t linear = ((uint32_t) segment << 4) + offset;

    if (offset > CPU_SEGMENT_SIZE || size > CPU_SEGMENT_SIZE - offset || linear > CPU_MEMORY_SIZE ||
        size > CPU_MEMORY_SIZE - linear) {
        return false;
    }
    *linear_out = linear;

    return true;
}

bool cpu_read(Vm *vm, uint16_t segment, uint32_t offset, void *out, uint32_t size)
{
    uint32_t linear;

    return cpu_linear(segment, offset, size, &linear) && vm->backend->read(vm, linear, out, size);
}

bool cpu_write(Vm *vm, uint16_t segment, uint32_t offset, const void *bytes, uint32_t size)
{
    uint32_t linear;

    return cpu_linear(segment, offset, size, &linear) &&
           vm->backend->write(vm, linear, bytes, size);
}

bool cpu_read16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t *value_out)
{
    uint8_t bytes[2];

    if (!cpu_read(vm, segment, offset, bytes, sizeof(bytes))) {
        return false;
    }
    *value_out = (uint16_t) (bytes[0] | (bytes[1] << 8));

    return true;
}

bool cpu_write16(Vm *vm, uint16_t segment, uint32_t offset, uint16_t value)
{
    uint8_t bytes[2] = {(uint8_t) (value & 0xFFU), (uint8_t) (value >> 8)};

    return cpu_write(vm, segment, offset, bytes, sizeof(bytes));
}

/* SP goes down by 2 inside its segment, wrapping at 0 as the processor's does. */
bool cpu_push16(Vm *vm, GuestRegs *regs, uint16_t value)
{
    uint32_t sp = (regs->esp - 2U) & OFFSET_MASK;

    if (!cpu_write16(vm, regs->ss, sp, value)) {
        return false;
    }
    regs->esp = (regs->esp & ~OFFSET_MASK) | sp;

    return true;
}

static cpu_next_t serve(Vm *vm, cpu_step_t step, const CpuEvent *event, GuestRegs *regs)
{
    const CpuCallouts *callouts = vm->callouts;

    switch (step) {
    case CpuStepInterrupt:
        return callouts->interrupt(vm, (uint8_t) event->vector, regs);
    case CpuStepPort:
        return callouts->port(vm, (uint16_t) event->address, regs);
    case CpuStepHalt:
        return callouts->halt(vm, regs);
    case CpuStepFault:
        return callouts->fault(vm, event, regs);
    case CpuStepNotRun:
    default:
        return CpuStop;
    }
}

bool cpu_run(Vm *vm, GuestRegs *regs)
{
    for (;;) {
        CpuEvent event = {0, 0, 0};
        cpu_step_t step = vm->backend->step(vm, regs, &event);

        if (step == CpuStepNotRun) {
            return false;
        }
        if (serve(vm, step, &event, regs) == CpuStop) {
            return true;
        }
    }
}
