/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "frames.h"
#include "kernel_stacks.h"
#include "physmap.h"
#include "vm.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 32U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)
#define STACK_PAGES (KERNEL_STACK_SIZE / VM_PAGE_SIZE)

static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;

static void with_kernel(VmSpace *kernel)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0xA5, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);

    host_expect("kernel space created", vm_space_init(kernel, &allocator) == VmOk);
    host_expect("window table created", kernel_stacks_init(kernel));
}

static uint32_t free_frames(void)
{
    return (uint32_t) frame_free_count(&allocator);
}

static void test_geometry(void)
{
    KernelStack first = kernel_stack_of(0);
    KernelStack last = kernel_stack_of(KERNEL_STACK_SLOTS - 1);

    host_expect_u32("slot 0 starts past its guard", first.base,
                    VM_KERNEL_STACKS_BASE + KERNEL_STACK_GUARD_SIZE);
    host_expect_u32("slot 0 is 32 KiB", first.top - first.base, KERNEL_STACK_SIZE);
    host_expect_u32("the next slot's guard follows",
                    kernel_stack_of(1).base - KERNEL_STACK_GUARD_SIZE, first.top);
    host_expect_u32("the last slot ends the window", last.top,
                    VM_KERNEL_STACKS_BASE + VM_KERNEL_STACKS_SIZE);
    host_expect_string("named in a fault report", vm_arena_name(first.base), "kstack");
    host_expect_string("its guard too", vm_arena_name(VM_KERNEL_STACKS_BASE), "kstack");
    host_expect_string("past the window",
                       vm_arena_name(VM_KERNEL_STACKS_BASE + VM_KERNEL_STACKS_SIZE), "reserved");
}

static void test_map_and_unmap(void)
{
    VmSpace kernel;
    KernelStack stack;
    uint32_t flags;

    with_kernel(&kernel);
    uint32_t baseline = free_frames();

    host_expect("slot 3 mapped", kernel_stack_map(&kernel, 3, &stack) == KernelStackOk);
    host_expect_u32("one frame per page, no new table", free_frames(), baseline - STACK_PAGES);
    host_expect_u32("where the slot says", stack.base, kernel_stack_of(3).base);

    bool supervisor = true;
    for (uint32_t va = stack.base; va < stack.top; va += VM_PAGE_SIZE) {
        supervisor = supervisor && vm_lookup(&kernel, va, NULL, &flags) &&
                     flags == (VmPagePresent | VmPageWritable);
    }
    host_expect("every page supervisor read-write", supervisor);
    host_expect("the guard maps nothing",
                !vm_lookup(&kernel, stack.base - KERNEL_STACK_GUARD_SIZE, NULL, NULL));
    host_expect("the table is never user",
                (vm_directory_flags(&kernel, stack.base) & VmPageUser) == 0);

    host_expect("a mapped slot is refused",
                kernel_stack_map(&kernel, 3, &stack) == KernelStackInUse);
    host_expect("a slot past the pool is refused",
                kernel_stack_map(&kernel, KERNEL_STACK_SLOTS, &stack) == KernelStackBadSlot);

    kernel_stack_unmap(&kernel, 3);
    host_expect_u32("every frame back", free_frames(), baseline);
    host_expect("the shared table stays",
                (vm_directory_flags(&kernel, stack.base) & VmPagePresent) != 0);

    physmap_set_offset(0);
}

/* A space created after the window sees a stack mapped after it was created. */
static void test_shared_with_spaces(void)
{
    VmSpace kernel;
    VmSpace process;
    KernelStack stack;
    uint32_t pa;
    uint32_t process_pa;

    with_kernel(&kernel);
    host_expect("process space created", vm_space_create(&process, &allocator, &kernel) == VmOk);
    host_expect("slot 0 mapped", kernel_stack_map(&kernel, 0, &stack) == KernelStackOk);
    host_expect("the process sees it", vm_lookup(&kernel, stack.base, &pa, NULL) &&
                                           vm_lookup(&process, stack.base, &process_pa, NULL) &&
                                           pa == process_pa);

    kernel_stack_unmap(&kernel, 0);
    host_expect("and sees it go", !vm_lookup(&process, stack.base, NULL, NULL));
    host_expect_u32("destroy leaves the shared table alone", (uint32_t) vm_space_destroy(&process),
                    0);
    host_expect("the kernel keeps it",
                (vm_directory_flags(&kernel, stack.base) & VmPagePresent) != 0);

    physmap_set_offset(0);
}

static void test_out_of_frames(void)
{
    VmSpace kernel;
    KernelStack stack;

    with_kernel(&kernel);

    uint32_t frame;
    while (free_frames() > STACK_PAGES - 1) {
        frame_alloc(&allocator, &frame);
    }
    uint32_t baseline = free_frames();

    host_expect("too few frames", kernel_stack_map(&kernel, 5, &stack) == KernelStackNoMemory);
    host_expect_u32("nothing kept", free_frames(), baseline);
    host_expect("nothing mapped", !vm_lookup(&kernel, kernel_stack_of(5).base, NULL, NULL));

    physmap_set_offset(0);
}

void test_kernel_stacks(void)
{
    test_geometry();
    test_map_and_unmap();
    test_shared_with_spaces();
    test_out_of_frames();
}
