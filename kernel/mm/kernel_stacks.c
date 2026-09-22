/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel_stacks.h"

#include "frames.h"

bool kernel_stacks_init(VmSpace *kernel)
{
    return vm_add_table(kernel, VM_KERNEL_STACKS_BASE) == VmOk;
}

KernelStack kernel_stack_of(uint32_t slot)
{
    uint32_t base = VM_KERNEL_STACKS_BASE + slot * KERNEL_STACK_SLOT_SIZE + KERNEL_STACK_GUARD_SIZE;
    KernelStack stack = {base, base + KERNEL_STACK_SIZE};

    return stack;
}

kernel_stack_error_t kernel_stack_map(VmSpace *kernel, uint32_t slot, KernelStack *stack_out)
{
    if (slot >= KERNEL_STACK_SLOTS) {
        return KernelStackBadSlot;
    }

    KernelStack stack = kernel_stack_of(slot);

    if (vm_lookup(kernel, stack.base, NULL, NULL)) {
        return KernelStackInUse;
    }

    for (uint32_t va = stack.base; va < stack.top; va += VM_PAGE_SIZE) {
        uint32_t frame;

        if (frame_alloc(kernel->allocator, &frame) != PhysOk) {
            goto out_of_memory;
        }

        if (vm_map_page(kernel, va, frame, VmPageWritable) != VmOk) {
            frame_free(kernel->allocator, frame);
            goto out_of_memory;
        }
    }

    *stack_out = stack;

    return KernelStackOk;

out_of_memory:
    kernel_stack_unmap(kernel, slot);

    return KernelStackNoMemory;
}

void kernel_stack_unmap(VmSpace *kernel, uint32_t slot)
{
    if (slot >= KERNEL_STACK_SLOTS) {
        return;
    }

    KernelStack stack = kernel_stack_of(slot);

    for (uint32_t va = stack.base; va < stack.top; va += VM_PAGE_SIZE) {
        uint32_t frame;

        if (vm_unmap_page(kernel, va, &frame) == VmOk) {
            frame_free(kernel->allocator, frame);
        }
    }
}
