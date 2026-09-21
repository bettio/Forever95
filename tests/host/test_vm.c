/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "frames.h"
#include "physmap.h"
#include "vm.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 16U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

#define USER_PAGE 0x00400000U
#define ALL_USER (VmPagePresent | VmPageWritable | VmPageUser)

/* Stands in for physical memory from 1 MiB, where the tables are built. */
static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;
static unsigned invalidations;

static void count_invalidation(void)
{
    invalidations++;
}

static void with_space(VmSpace *space)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0xA5, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);

    host_expect("space created", vm_space_init(space, &allocator) == VmOk);
    space->invalidate = count_invalidation;
    invalidations = 0;
}

static uint32_t free_frames(void)
{
    return (uint32_t) frame_free_count(&allocator);
}

static void test_map_and_lookup(void)
{
    VmSpace space;
    uint32_t pa;
    uint32_t flags;

    with_space(&space);
    host_expect_u32("the directory took a frame", free_frames(), RAM_FRAMES - 1);
    host_expect("an empty space maps nothing", !vm_lookup(&space, USER_PAGE, NULL, NULL));

    host_expect("mapped",
                vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageWritable | VmPageUser) == VmOk);
    host_expect_u32("a table was added", free_frames(), RAM_FRAMES - 2);
    host_expect("found", vm_lookup(&space, USER_PAGE + 0x456, &pa, &flags));
    host_expect_u32("the byte inside the page", pa, 0x00123456U);
    host_expect_u32("present, writable, user", flags, ALL_USER);
    host_expect_u32("the table is open to user pages", vm_directory_flags(&space, USER_PAGE),
                    ALL_USER);
    host_expect("the next page is not mapped",
                !vm_lookup(&space, USER_PAGE + VM_PAGE_SIZE, NULL, NULL));

    host_expect("a neighbour shares the table",
                vm_map_page(&space, USER_PAGE + VM_PAGE_SIZE, 0x00200000U, 0) == VmOk);
    host_expect_u32("no second table", free_frames(), RAM_FRAMES - 2);
    host_expect("found as supervisor read-only",
                vm_lookup(&space, USER_PAGE + VM_PAGE_SIZE, NULL, &flags) &&
                    flags == VmPagePresent);
    host_expect_u32("adding pages invalidates nothing", invalidations, 0);

    physmap_set_offset(0);
}

static void test_refusals(void)
{
    VmSpace space;

    with_space(&space);
    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageUser);

    host_expect("mapped twice",
                vm_map_page(&space, USER_PAGE, 0x00124000U, VmPageUser) == VmAlreadyMapped);
    host_expect("the first mapping kept", vm_lookup(&space, USER_PAGE, NULL, NULL));
    host_expect("virtual address misaligned",
                vm_map_page(&space, USER_PAGE + 4, 0x00123000U, 0) == VmMisaligned);
    host_expect("physical address misaligned",
                vm_map_page(&space, USER_PAGE + VM_PAGE_SIZE, 0x00123004U, 0) == VmMisaligned);
    host_expect("user page below 4 MiB", vm_map_page(&space, VM_USER_BASE - VM_PAGE_SIZE, 0,
                                                     VmPageUser) == VmOutsideUserArena);
    host_expect("user null page", vm_map_page(&space, 0, 0, VmPageUser) == VmOutsideUserArena);
    host_expect("user page in the system arena",
                vm_map_page(&space, VM_USER_LIMIT, 0, VmPageUser) == VmOutsideUserArena);
    host_expect("made user in the system arena",
                vm_protect_page(&space, VM_USER_LIMIT, VmPageUser) == VmOutsideUserArena);
    host_expect("unmapping what is not mapped",
                vm_unmap_page(&space, USER_PAGE + VM_PAGE_SIZE, NULL) == VmNotMapped);
    host_expect("protecting what is not mapped",
                vm_protect_page(&space, 0x00800000U, VmPageWritable) == VmNotMapped);

    physmap_set_offset(0);
}

static void test_system_arena(void)
{
    VmSpace space;
    uint32_t flags;

    with_space(&space);

    host_expect("supervisor page in the system arena",
                vm_map_page(&space, PHYSMAP_BASE, 0, VmPageWritable) == VmOk);
    host_expect("its table is never user",
                (vm_directory_flags(&space, PHYSMAP_BASE) & VmPageUser) == 0);
    host_expect("the page is supervisor",
                vm_lookup(&space, PHYSMAP_BASE, NULL, &flags) && (flags & VmPageUser) == 0);

    host_expect("supervisor page below 4 MiB",
                vm_map_page(&space, 0x00100000U, 0x00100000U, VmPageWritable) == VmOk);
    host_expect("the kernel image's table is never user",
                (vm_directory_flags(&space, 0x00100000U) & VmPageUser) == 0);

    physmap_set_offset(0);
}

static void test_unmap_frees_tables(void)
{
    VmSpace space;
    uint32_t old_pa = 0;

    with_space(&space);
    uint32_t baseline = free_frames();

    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageUser);
    vm_map_page(&space, USER_PAGE + VM_PAGE_SIZE, 0x00124000U, VmPageUser);

    host_expect("unmapped", vm_unmap_page(&space, USER_PAGE, &old_pa) == VmOk);
    host_expect_u32("the frame it held", old_pa, 0x00123000U);
    host_expect("gone", !vm_lookup(&space, USER_PAGE, NULL, NULL));
    host_expect_u32("the table stays while in use", free_frames(), baseline - 1);
    host_expect_u32("one invalidation", invalidations, 1);

    vm_unmap_page(&space, USER_PAGE + VM_PAGE_SIZE, NULL);
    host_expect_u32("the empty table freed", free_frames(), baseline);
    host_expect_u32("no directory entry left", vm_directory_flags(&space, USER_PAGE), 0);

    physmap_set_offset(0);
}

static void test_protect(void)
{
    VmSpace space;
    uint32_t pa;
    uint32_t flags;

    with_space(&space);
    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageWritable | VmPageUser);

    host_expect("made read-only", vm_protect_page(&space, USER_PAGE, VmPageUser) == VmOk);
    host_expect("still present, now read-only",
                vm_lookup(&space, USER_PAGE, &pa, &flags) && flags == (VmPagePresent | VmPageUser));
    host_expect_u32("the same frame", pa, 0x00123000U);
    host_expect_u32("weakening a page invalidates", invalidations, 1);

    physmap_set_offset(0);
}

static void test_ranges(void)
{
    VmSpace space;
    uint32_t pa;

    with_space(&space);
    uint32_t baseline = free_frames();

    /* Across a table boundary, so two tables are needed. */
    uint32_t va = 0x007FE000U;

    host_expect("range mapped",
                vm_map_range(&space, va, 0x00300000U, 4 * VM_PAGE_SIZE, VmPageWritable) == VmOk);
    host_expect("last page in the second table",
                vm_lookup(&space, va + 3 * VM_PAGE_SIZE, &pa, NULL) && pa == 0x00303000U);
    host_expect_u32("two tables", free_frames(), baseline - 2);

    invalidations = 0;
    vm_unmap_range(&space, va, 4 * VM_PAGE_SIZE);
    host_expect_u32("every table freed", free_frames(), baseline);
    host_expect_u32("one invalidation for the range", invalidations, 1);

    vm_map_page(&space, va + 2 * VM_PAGE_SIZE, 0x00400000U, 0);
    host_expect("a range over a mapped page refused",
                vm_map_range(&space, va, 0x00300000U, 4 * VM_PAGE_SIZE, 0) == VmAlreadyMapped);
    host_expect("what it mapped is undone", !vm_lookup(&space, va, NULL, NULL) &&
                                                !vm_lookup(&space, va + VM_PAGE_SIZE, NULL, NULL));
    host_expect("the page that was there kept",
                vm_lookup(&space, va + 2 * VM_PAGE_SIZE, NULL, NULL));

    physmap_set_offset(0);
}

static void test_out_of_frames(void)
{
    VmSpace space;
    uint32_t frame;

    with_space(&space);

    while (frame_alloc(&allocator, &frame) == PhysOk) {
    }

    host_expect("no frame for a table",
                vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageUser) == VmNoMemory);
    host_expect("nothing mapped", !vm_lookup(&space, USER_PAGE, NULL, NULL));

    physmap_set_offset(0);
}

static void test_arena_names(void)
{
    host_expect_string("page 0", vm_arena_name(0x00000010U), "null");
    host_expect_string("the kernel's low memory", vm_arena_name(0x00100000U), "low");
    host_expect_string("the last low byte", vm_arena_name(VM_USER_BASE - 1), "low");
    host_expect_string("an EXE base", vm_arena_name(VM_USER_BASE), "private");
    host_expect_string("the shared arena", vm_arena_name(VM_SHARED_BASE), "shared");
    host_expect_string("KERNEL32's thunks", vm_arena_name(0xBFF70000U), "system-dll");
    host_expect_string("the direct map", vm_arena_name(PHYSMAP_BASE), "physmap");
    host_expect_string("the last direct map byte", vm_arena_name(PHYSMAP_LIMIT - 1), "physmap");
    host_expect_string("above the direct map", vm_arena_name(PHYSMAP_LIMIT), "reserved");
    host_expect_string("the top", vm_arena_name(0xFFFFFFFFU), "reserved");
}

void test_vm(void)
{
    test_arena_names();
    test_map_and_lookup();
    test_refusals();
    test_system_arena();
    test_unmap_frees_tables();
    test_protect();
    test_ranges();
    test_out_of_frames();
}
