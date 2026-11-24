/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shell_page.h"

#include "kernel_stacks.h"
#include "libk.h"
#include "paging.h"
#include "physmap.h"
#include "thread.h"

_Static_assert(KERNEL_STACK_SLOTS *SHELL_PAGE_BLOCK <= VM_PAGE_SIZE,
               "every thread slot has a block in the page");

static uint8_t *page;

bool shell_page_boot(PhysAllocator *allocator)
{
    PhysRange range;

    if (phys_allocate_aligned_range(allocator, VM_PAGE_SIZE, PHYS_FRAME_SIZE, &range) != PhysOk) {
        return false;
    }
    page = phys_to_virt(range.base);
    memset(page, 0, VM_PAGE_SIZE);

    return vm_map_page(paging_kernel_space(), SHELL_PAGE_ADDRESS, range.base,
                       VmPageUser | VmPageWritable) == VmOk;
}

uint32_t shell_page_block(void)
{
    const Thread *thread = thread_current();
    uint32_t slot = thread != NULL ? (thread->kernel_stack.base - VM_KERNEL_STACKS_BASE) /
                                         KERNEL_STACK_SLOT_SIZE
                                   : 0U;

    return SHELL_PAGE_ADDRESS + (slot % KERNEL_STACK_SLOTS) * SHELL_PAGE_BLOCK;
}

uint8_t *shell_page_bytes(uint32_t address)
{
    return page + (address - SHELL_PAGE_ADDRESS);
}
