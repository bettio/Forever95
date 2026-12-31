/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "vmhost_fake.h"

#include <string.h>

#include "segments.h"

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

    if (next->act != NULL) {
        next->act(vm, regs);
    }
    *event = next->event;
    regs->eip = next->eip;

    return next->kind;
}

/* Where @p size bytes at @p linear are in the fake, by its mode; NULL outside its memory. */
static uint8_t *bytes_at(Vm *vm, uint32_t linear, uint32_t size)
{
    VmhostFake *fake = fake_of(vm);

    /*
     * A protected-mode VM's memory is the arena, whole; one with a low
     * megabyte has that too, and may ask to have no more than it was given.
     */
    if (vm->mode == CpuModeProtected && !fake->only_given &&
        (!vm->low || linear >= VMHOST_FAKE_ARENA_BASE)) {
        uint32_t offset = linear - VMHOST_FAKE_ARENA_BASE;

        if (linear < VMHOST_FAKE_ARENA_BASE || offset > VMHOST_FAKE_ARENA_SIZE ||
            size > VMHOST_FAKE_ARENA_SIZE - offset) {
            return NULL;
        }
        return &fake->arena[offset];
    }
    if (linear <= CPU_MEMORY_SIZE && size <= CPU_MEMORY_SIZE - linear) {
        return &fake->memory[linear];
    }

    uint32_t past = linear - VMHOST_FAKE_ARENA_BASE;

    /* What a guest with a megabyte was given past it, and nothing it was not. */
    if (linear < VMHOST_FAKE_ARENA_BASE || past > fake->reserved || size > fake->reserved - past) {
        return NULL;
    }

    return &fake->arena[past];
}

static bool copy_out(Vm *vm, uint32_t linear, void *out, uint32_t size)
{
    uint8_t *at = bytes_at(vm, linear, size);

    if (at == NULL) {
        return false;
    }
    memcpy(out, at, size);

    return true;
}

static bool copy_in(Vm *vm, uint32_t linear, const void *bytes, uint32_t size)
{
    uint8_t *at = bytes_at(vm, linear, size);

    if (at == NULL) {
        return false;
    }
    memcpy(at, bytes, size);

    return true;
}

static bool segments_set(Vm *vm, uint16_t first, uint32_t count, const CpuDescriptor *descriptors)
{
    VmhostFake *fake = fake_of(vm);

    (void) first;
    (void) count;
    (void) descriptors;
    if (fake->refuse_sets) {
        return false;
    }
    fake->sets++;

    return true;
}

static void segments_clear(Vm *vm, uint16_t first, uint32_t count)
{
    (void) first;
    (void) count;
    fake_of(vm)->clears++;
}

static bool memory_reserve(Vm *vm, uint32_t size, uint32_t *linear_out)
{
    VmhostFake *fake = fake_of(vm);
    uint32_t pages = (size + 0xFFFU) & ~0xFFFU;

    if (size == 0 || pages < size || pages > VMHOST_FAKE_ARENA_SIZE - fake->reserved) {
        return false;
    }
    *linear_out = VMHOST_FAKE_ARENA_BASE + fake->reserved;
    fake->reserved += pages;

    return true;
}

static bool memory_commit(Vm *vm, uint32_t linear, uint32_t size)
{
    return bytes_at(vm, linear, size) != NULL;
}

static void memory_release(Vm *vm, uint32_t linear)
{
    fake_of(vm)->released++;
    fake_of(vm)->released_at = linear;
}

static uint32_t memory_free(Vm *vm)
{
    return VMHOST_FAKE_ARENA_SIZE - fake_of(vm)->reserved;
}

static void memory_shrink(Vm *vm, uint32_t linear, uint32_t size)
{
    fake_of(vm)->shrunk_at = linear;
    fake_of(vm)->shrunk_to = size;
}

static void *host_at(Vm *vm, uint32_t linear, uint32_t size)
{
    return bytes_at(vm, linear, size);
}

/* Stubs in no code at all: only their address, as the native backend's blocks place them. */
static bool entries_make(Vm *vm, uint16_t first_index, uint32_t count, CpuEntries *out)
{
    uint16_t selector;

    if (!cpu_selectors_alloc(vm, 1, &selector)) {
        return false;
    }
    out->selector = selector;
    out->first_offset = 8;
    out->stride = 6;
    out->first_index = first_index;
    out->count = count;

    return true;
}

static uint16_t coprocessor_status(Vm *vm)
{
    return fake_of(vm)->coprocessor;
}

/* FNCLEX leaves the stack's top and the conditions. */
static void coprocessor_clear(Vm *vm)
{
    fake_of(vm)->coprocessor &= 0x7F00U;
}

static const CpuBackend fake_backend = {.step = take_step,
                                        .read = copy_out,
                                        .write = copy_in,
                                        .segments_set = segments_set,
                                        .segments_clear = segments_clear,
                                        .memory_reserve = memory_reserve,
                                        .memory_commit = memory_commit,
                                        .memory_release = memory_release,
                                        .host_at = host_at,
                                        .entries_make = entries_make,
                                        .memory_free = memory_free,
                                        .memory_shrink = memory_shrink};

/* The same with a coprocessor, for vmhost_fake_coprocessor. */
static CpuBackend with_coprocessor;

void vmhost_fake_start(Vm *vm, VmhostFake *fake, const VmhostFakeStep *steps, uint32_t count)
{
    memset(fake->memory, 0, sizeof(fake->memory));
    memset(fake->arena, 0, sizeof(fake->arena));
    fake->reserved = 0;
    fake->released = 0;
    fake->released_at = 0;
    fake->shrunk_at = 0;
    fake->shrunk_to = 0;
    fake->sets = 0;
    fake->clears = 0;
    fake->refuse_sets = false;
    fake->only_given = false;
    fake->coprocessor = 0;
    fake->steps = steps;
    fake->count = count;
    fake->taken = 0;
    vm->backend = &fake_backend;
    vm->backend_context = fake;
    vm->closed = NULL;
    vm->mode = CpuModeReal;
    vm->segments = NULL;
    vm->low = false;
    vm->wide = false;
    vm->shadow = false;
    vm->return_cs = 0;
    vm->return_ip = 0;
    vm->stack_ss = 0;
    vm->stack_esp = 0;
    vm->depth = 0;
    vm->interrupts = true;
}

void vmhost_fake_coprocessor(Vm *vm, uint16_t status)
{
    with_coprocessor = fake_backend;
    with_coprocessor.coprocessor_status = coprocessor_status;
    with_coprocessor.coprocessor_clear = coprocessor_clear;
    vm->backend = &with_coprocessor;
    fake_of(vm)->coprocessor = status;
}

void vmhost_fake_start_protected(Vm *vm, VmhostFake *fake, CpuSegments *segments,
                                 const VmhostFakeStep *steps, uint32_t count)
{
    vmhost_fake_start(vm, fake, steps, count);
    memset(segments, 0, sizeof(*segments));
    cpu_segments_start(vm, segments);
}
