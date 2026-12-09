/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "vmhost_fake.h"

#include <string.h>

static VmhostFake *fake_of(Vm *vm)
{
    return (VmhostFake *) vm->backend_context;
}

static cpu_step_t take_step(Vm *vm, GuestRegs *regs, CpuEvent *event)
{
    VmhostFake *fake = fake_of(vm);

    if (fake->taken >= fake->count) {
        return CpuStepNotRun;
    }

    const VmhostFakeStep *next = &fake->steps[fake->taken++];

    *event = next->event;
    regs->eip = next->eip;

    return next->kind;
}

static bool copy_out(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    if (linear > CPU_MEMORY_SIZE || size > CPU_MEMORY_SIZE - linear) {
        return false;
    }
    memcpy(out, &fake_of(vm)->memory[linear], size);

    return true;
}

static bool copy_in(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    if (linear > CPU_MEMORY_SIZE || size > CPU_MEMORY_SIZE - linear) {
        return false;
    }
    memcpy(&fake_of(vm)->memory[linear], bytes, size);

    return true;
}

static const CpuBackend fake_backend = {take_step, copy_out, copy_in};

void vmhost_fake_start(Vm *vm, VmhostFake *fake, const VmhostFakeStep *steps, uint32_t count)
{
    memset(fake->memory, 0, sizeof(fake->memory));
    fake->steps = steps;
    fake->count = count;
    fake->taken = 0;
    vm->backend = &fake_backend;
    vm->backend_context = fake;
}
