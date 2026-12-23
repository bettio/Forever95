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
#define SYSTEM_DLL_PAGE 0xBFF70000U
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

/*
 * A table outside the user arena may be shared into every process directory,
 * so emptying it must not free it; and one added before a space is created is
 * shared into it.
 */
static void test_system_tables_persist(void)
{
    VmSpace kernel;
    VmSpace space;

    with_space(&kernel);
    uint32_t before = free_frames();

    host_expect("a table added", vm_add_table(&kernel, VM_KERNEL_STACKS_BASE) == VmOk);
    host_expect_u32("one frame for it", free_frames(), before - 1);
    host_expect("adding it again is harmless",
                vm_add_table(&kernel, VM_KERNEL_STACKS_BASE) == VmOk &&
                    free_frames() == before - 1);
    host_expect("supervisor", (vm_directory_flags(&kernel, VM_KERNEL_STACKS_BASE) &
                               (VmPagePresent | VmPageUser)) == VmPagePresent);

    vm_space_create(&space, &allocator, &kernel);
    vm_map_page(&kernel, VM_KERNEL_STACKS_BASE, 0x00123000U, VmPageWritable);
    host_expect("a page mapped later is seen by the space",
                vm_lookup(&space, VM_KERNEL_STACKS_BASE, NULL, NULL));

    vm_unmap_page(&kernel, VM_KERNEL_STACKS_BASE, NULL);
    host_expect("emptied, the shared table stays",
                (vm_directory_flags(&kernel, VM_KERNEL_STACKS_BASE) & VmPagePresent) != 0 &&
                    (vm_directory_flags(&space, VM_KERNEL_STACKS_BASE) & VmPagePresent) != 0);

    vm_space_destroy(&space);

    physmap_set_offset(0);
}

/*
 * The system-DLL arena is inside the user arena, so its table carries the user
 * bit, yet it is the kernel's and every process directory shares it: a page
 * mapped there once is seen by all of them, and no process frees the table.
 */
static void test_system_dll_table_shared(void)
{
    VmSpace kernel;
    VmSpace space;
    uint32_t pa;
    uint32_t flags;

    with_space(&kernel);
    host_expect("a thunk page mapped",
                vm_map_page(&kernel, SYSTEM_DLL_PAGE, 0x00123000U, VmPageUser) == VmOk);
    host_expect_u32("its table is open to user pages",
                    vm_directory_flags(&kernel, SYSTEM_DLL_PAGE) & VmPageUser, VmPageUser);

    uint32_t before = free_frames();
    host_expect("a process space", vm_space_create(&space, &allocator, &kernel) == VmOk);
    host_expect("which sees the same page, user read-only",
                vm_lookup(&space, SYSTEM_DLL_PAGE, &pa, &flags) && pa == 0x00123000U &&
                    flags == (VmPagePresent | VmPageUser));
    host_expect_u32("no second table for it", free_frames(), before - 1);

    host_expect_u32("its pages are not counted as the process's",
                    (uint32_t) vm_space_destroy(&space), 0);
    host_expect_u32("and its table is not freed with it", free_frames(), before);
    host_expect("the kernel still maps the page", vm_lookup(&kernel, SYSTEM_DLL_PAGE, NULL, NULL));

    vm_unmap_page(&kernel, SYSTEM_DLL_PAGE, NULL);
    host_expect("emptied, the shared table stays",
                (vm_directory_flags(&kernel, SYSTEM_DLL_PAGE) & VmPagePresent) != 0);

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

/*
 * A process space sees the kernel's entries and nothing else of it, and two
 * process spaces give one address two different frames.
 */
static void test_shared_kernel_entries(void)
{
    VmSpace kernel;
    VmSpace first;
    VmSpace second;
    uint32_t pa;
    uint32_t flags;

    with_space(&kernel);
    vm_map_page(&kernel, 0x00100000U, 0x00100000U, VmPageWritable);
    vm_map_page(&kernel, PHYSMAP_BASE, 0, VmPageWritable);
    vm_map_page(&kernel, USER_PAGE, 0x00150000U, VmPageWritable);
    uint32_t baseline = free_frames();

    host_expect("first created", vm_space_create(&first, &allocator, &kernel) == VmOk);
    host_expect("second created", vm_space_create(&second, &allocator, &kernel) == VmOk);
    host_expect_u32("a directory each, and no table", free_frames(), baseline - 2);
    host_expect("the flush is the kernel's", first.invalidate == count_invalidation);

    host_expect("the kernel image is shared", vm_lookup(&first, 0x00100000U, &pa, &flags) &&
                                                  pa == 0x00100000U &&
                                                  flags == (VmPagePresent | VmPageWritable));
    host_expect("the direct map is shared", vm_lookup(&second, PHYSMAP_BASE, &pa, NULL) && pa == 0);
    host_expect("the kernel's user-arena page is not", !vm_lookup(&first, USER_PAGE, NULL, NULL));

    vm_map_page(&first, USER_PAGE, 0x00123000U, VmPageWritable | VmPageUser);
    vm_map_page(&second, USER_PAGE, 0x00124000U, VmPageWritable | VmPageUser);
    host_expect("one address, the first frame",
                vm_lookup(&first, USER_PAGE, &pa, NULL) && pa == 0x00123000U);
    host_expect("one address, the second frame",
                vm_lookup(&second, USER_PAGE, &pa, NULL) && pa == 0x00124000U);
    host_expect("the kernel keeps its own",
                vm_lookup(&kernel, USER_PAGE, &pa, NULL) && pa == 0x00150000U);

    host_expect("a shared entry cannot be made user",
                vm_map_page(&first, 0x00200000U, 0x00200000U, VmPageUser) == VmOutsideUserArena);

    host_expect_u32("destroy counts the page left", (uint32_t) vm_space_destroy(&first), 1);
    host_expect_u32("and the second counts its own", (uint32_t) vm_space_destroy(&second), 1);
    host_expect_u32("every table and directory back", free_frames(), baseline);
    host_expect("the kernel's tables survive", vm_lookup(&kernel, 0x00100000U, &pa, NULL) &&
                                                   pa == 0x00100000U &&
                                                   vm_lookup(&kernel, PHYSMAP_BASE, NULL, NULL));

    physmap_set_offset(0);
}

static void test_destroy_clean_space(void)
{
    VmSpace kernel;
    VmSpace space;

    with_space(&kernel);
    uint32_t baseline = free_frames();

    vm_space_create(&space, &allocator, &kernel);
    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageUser);
    vm_unmap_page(&space, USER_PAGE, NULL);

    host_expect_u32("nothing left mapped", (uint32_t) vm_space_destroy(&space), 0);
    host_expect_u32("the directory back", free_frames(), baseline);

    physmap_set_offset(0);
}

/* The word the processor reads: write-through set, neither cache disable nor the attribute bit. */
static void test_write_combined(void)
{
    VmSpace space;
    uint32_t flags;

    with_space(&space);
    host_expect("mapped write combined",
                vm_map_page(&space, USER_PAGE, 0x00123000U,
                            VmPageWritable | VmPageUser | VmPageWriteCombined) == VmOk);

    const uint32_t *directory = phys_to_virt(space.directory);
    const uint32_t *table = phys_to_virt(directory[USER_PAGE >> 22] & ~0xFFFU);

    host_expect_u32("its entry", table[(USER_PAGE >> 12) & 0x3FFU], 0x0012300FU);
    host_expect("found so", vm_lookup(&space, USER_PAGE, NULL, &flags) &&
                                flags == (uint32_t) (ALL_USER | VmPageWriteCombined));

    physmap_set_offset(0);
}

/* The frame outlives the access, which is what makes NOACCESS a protection. */
static void test_no_access(void)
{
    VmSpace space;
    uint32_t pa;
    uint32_t flags;
    uint32_t old_pa = 0;

    with_space(&space);
    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageWritable | VmPageUser);

    host_expect("made no-access", vm_protect_page(&space, USER_PAGE, VmPageNoAccess) == VmOk);
    host_expect("still holds its frame, not present", vm_lookup(&space, USER_PAGE, &pa, &flags) &&
                                                          pa == 0x00123000U &&
                                                          flags == VmPageNoAccess);
    host_expect_u32("weakening invalidates", invalidations, 1);
    host_expect("the address stays taken",
                vm_map_page(&space, USER_PAGE, 0x00124000U, VmPageUser) == VmAlreadyMapped);

    host_expect("made read-write again",
                vm_protect_page(&space, USER_PAGE, VmPageWritable | VmPageUser) == VmOk);
    host_expect("the same frame, present", vm_lookup(&space, USER_PAGE, &pa, &flags) &&
                                               pa == 0x00123000U && flags == ALL_USER);

    host_expect("mapped no-access from the start",
                vm_map_page(&space, USER_PAGE + VM_PAGE_SIZE, 0x00125000U,
                            VmPageNoAccess | VmPageUser) == VmOk);
    host_expect("not present", vm_lookup(&space, USER_PAGE + VM_PAGE_SIZE, NULL, &flags) &&
                                   (flags & VmPagePresent) == 0);
    host_expect("a no-access page unmaps",
                vm_unmap_page(&space, USER_PAGE + VM_PAGE_SIZE, &old_pa) == VmOk &&
                    old_pa == 0x00125000U);
    host_expect("and is gone", !vm_lookup(&space, USER_PAGE + VM_PAGE_SIZE, NULL, NULL));

    physmap_set_offset(0);
}

/* What a file mapping's write-back and fill go by (ADR-201): the processor's marks. */
static void test_marks(void)
{
    VmSpace space;
    uint32_t flags;

    with_space(&space);
    host_expect_u32("nothing mapped has no marks", vm_marks(&space, USER_PAGE), 0);

    vm_map_page(&space, USER_PAGE, 0x00123000U, VmPageWritable | VmPageUser);
    host_expect_u32("a new page is unmarked", vm_marks(&space, USER_PAGE), 0);

    vm_mark_used(&space, USER_PAGE + 0x10U, false);
    host_expect_u32("a read marks it accessed", vm_marks(&space, USER_PAGE), VmMarkAccessed);
    host_expect("and lookup still reports only its flags",
                vm_lookup(&space, USER_PAGE, NULL, &flags) && flags == ALL_USER);

    vm_mark_used(&space, USER_PAGE, true);
    host_expect_u32("a write marks it dirty too", vm_marks(&space, USER_PAGE),
                    VmMarkAccessed | VmMarkDirty);
    host_expect_u32("marking invalidates nothing", invalidations, 0);

    vm_clear_dirty(&space, USER_PAGE);
    host_expect_u32("clearing leaves it accessed", vm_marks(&space, USER_PAGE), VmMarkAccessed);
    host_expect_u32("and flushes, so the next write marks it", invalidations, 1);
    vm_clear_dirty(&space, USER_PAGE);
    host_expect_u32("a clean page needs no flush", invalidations, 1);

    vm_mark_used(&space, USER_PAGE + VM_PAGE_SIZE, true);
    host_expect_u32("marking nothing mapped makes nothing",
                    vm_marks(&space, USER_PAGE + VM_PAGE_SIZE), 0);

    physmap_set_offset(0);
}

/*
 * A range's dirty pages, one bit each from the page holding its start, and
 * every mark of the range cleared with one flush (ADR-253).
 */
static void test_dirty_range(void)
{
    VmSpace space;
    uint8_t map[2];

    with_space(&space);
    for (uint32_t page = 0; page < 4; page++) {
        vm_map_page(&space, USER_PAGE + page * VM_PAGE_SIZE, 0x00123000U + page * VM_PAGE_SIZE,
                    VmPageWritable | VmPageUser);
    }
    vm_mark_used(&space, USER_PAGE + VM_PAGE_SIZE, true);
    vm_mark_used(&space, USER_PAGE + 3U * VM_PAGE_SIZE + 0x20U, true);
    vm_mark_used(&space, USER_PAGE + 2U * VM_PAGE_SIZE, false);

    host_expect_u32("a range from inside its first page counts its dirty pages",
                    vm_dirty_pages(&space, USER_PAGE + 0x100U, 3U * VM_PAGE_SIZE + 0x10U, map, 16),
                    2);
    host_expect_u32("one bit a page, counted from the first", map[0], 0x0AU);
    host_expect_u32("a page only read is not dirty",
                    vm_dirty_pages(&space, USER_PAGE + 2U * VM_PAGE_SIZE, VM_PAGE_SIZE, map, 16),
                    0);
    host_expect_u32("pages past the map are not looked at",
                    vm_dirty_pages(&space, USER_PAGE, 4U * VM_PAGE_SIZE, map, 2), 1);
    host_expect_u32("an empty range has none", vm_dirty_pages(&space, USER_PAGE, 0, map, 16), 0);

    invalidations = 0;
    vm_clear_dirty_range(&space, USER_PAGE, 4U * VM_PAGE_SIZE);
    host_expect_u32("clearing a range flushes once", invalidations, 1);
    host_expect_u32("and leaves no page dirty",
                    vm_dirty_pages(&space, USER_PAGE, 4U * VM_PAGE_SIZE, map, 16), 0);
    host_expect_u32("a page cleared stays accessed", vm_marks(&space, USER_PAGE + VM_PAGE_SIZE),
                    VmMarkAccessed);
    vm_clear_dirty_range(&space, USER_PAGE, 4U * VM_PAGE_SIZE);
    host_expect_u32("a clean range needs no flush", invalidations, 1);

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
    host_expect_string("the kernel stacks, right above the direct map",
                       vm_arena_name(PHYSMAP_LIMIT), "kstack");
    host_expect_string("above the kernel stacks",
                       vm_arena_name(VM_KERNEL_STACKS_BASE + VM_KERNEL_STACKS_SIZE), "reserved");
    host_expect_string("the top", vm_arena_name(0xFFFFFFFFU), "reserved");
}

void test_vm(void)
{
    test_arena_names();
    test_map_and_lookup();
    test_refusals();
    test_system_arena();
    test_unmap_frees_tables();
    test_system_tables_persist();
    test_system_dll_table_shared();
    test_protect();
    test_ranges();
    test_out_of_frames();
    test_shared_kernel_entries();
    test_destroy_clean_space();
    test_write_combined();
    test_no_access();
    test_marks();
    test_dirty_range();
}
