/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "address_space.h"
#include "frames.h"
#include "physmap.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 32U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

#define PAGE VM_PAGE_SIZE
#define USER_RW (VmPageWritable | VmPageUser)
#define PROTECT_RW 0x04U
#define PROTECT_RO 0x02U

/* Stands in for physical memory from 1 MiB, dirty so that zeroing shows. */
static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;
static VmSpace kernel;

static void with_kernel(void)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0xA5, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);

    vm_space_init(&kernel, &allocator);
    vm_map_page(&kernel, 0x00100000U, 0x00100000U, VmPageWritable);
}

static uint32_t free_frames(void)
{
    return (uint32_t) frame_free_count(&allocator);
}

static bool is_zero_page(uint32_t pa)
{
    const uint8_t *bytes = phys_to_virt(pa);

    for (uint32_t i = 0; i < PAGE; i++) {
        if (bytes[i] != 0) {
            return false;
        }
    }

    return true;
}

/*
 * The region map's tables take a frame each, the first time each is needed
 * (the regions' at the first reservation, the runs' at the first commit), and
 * go back with the space.
 */
#define REGION_TABLE 1U
#define RUN_TABLE 1U

static uint32_t reserve(AddressSpace *space, uint32_t size)
{
    uint32_t base = 0;

    address_space_reserve(space, 0, size, RegionReservation, PROTECT_RW, &base);

    return base;
}

static void test_commit_backs_each_page(void)
{
    AddressSpace space;
    uint32_t first;
    uint32_t second;
    uint32_t flags;

    with_kernel();
    uint32_t baseline = free_frames();

    host_expect("created", address_space_create(&space, &allocator, &kernel));
    host_expect("the kernel is there", vm_lookup(&space.vm, 0x00100000U, NULL, NULL));

    uint32_t base = reserve(&space, 16 * 1024);
    host_expect_u32("a reservation takes no frame but its table's", free_frames(),
                    baseline - 1 - REGION_TABLE);
    host_expect("nothing mapped yet", !vm_lookup(&space.vm, base, NULL, NULL));

    host_expect("committed",
                address_space_commit(&space, base, 2 * PAGE, PROTECT_RW, USER_RW) == RegionsOk);
    host_expect_u32("two frames, a page table and the runs' table", free_frames(),
                    baseline - 4 - REGION_TABLE - RUN_TABLE);
    host_expect("each page its own frame", vm_lookup(&space.vm, base, &first, &flags) &&
                                               vm_lookup(&space.vm, base + PAGE, &second, NULL) &&
                                               first != second);
    host_expect_u32("user and writable", flags, VmPagePresent | USER_RW);
    host_expect("zeroed", is_zero_page(first) && is_zero_page(second));
    host_expect("the rest still unmapped", !vm_lookup(&space.vm, base + 2 * PAGE, NULL, NULL));

    host_expect("recommitted read-only",
                address_space_commit(&space, base, 2 * PAGE, PROTECT_RO, VmPageUser) == RegionsOk);
    host_expect("the same frame, now read-only", vm_lookup(&space.vm, base, &second, &flags) &&
                                                     second == first &&
                                                     flags == (VmPagePresent | VmPageUser));
    host_expect_u32("no frame taken for it", free_frames(),
                    baseline - 4 - REGION_TABLE - RUN_TABLE);

    host_expect("decommit one", address_space_decommit(&space, base, PAGE) == RegionsOk);
    host_expect("unmapped", !vm_lookup(&space.vm, base, NULL, NULL));
    host_expect_u32("its frame back", free_frames(), baseline - 3 - REGION_TABLE - RUN_TABLE);

    host_expect("release", address_space_release(&space, base) == RegionsOk);
    host_expect_u32("every frame and the page table back, the map's tables kept", free_frames(),
                    baseline - 1 - REGION_TABLE - RUN_TABLE);

    host_expect_u32("nothing left to count", (uint32_t) address_space_destroy(&space), 0);
    host_expect_u32("the directory back", free_frames(), baseline);

    physmap_set_offset(0);
}

static void test_no_access_commit(void)
{
    AddressSpace space;
    uint32_t flags;

    with_kernel();
    address_space_create(&space, &allocator, &kernel);

    uint32_t base = reserve(&space, PAGE);
    host_expect("committed no-access",
                address_space_commit(&space, base, PAGE, 0x01U, VmPageNoAccess | VmPageUser) ==
                    RegionsOk);
    host_expect("a frame, not present", vm_lookup(&space.vm, base, NULL, &flags) &&
                                            (flags & VmPagePresent) == 0 &&
                                            (flags & VmPageNoAccess) != 0);

    address_space_destroy(&space);
    physmap_set_offset(0);
}

static void test_protect(void)
{
    AddressSpace space;
    uint32_t before;
    uint32_t after;
    uint32_t flags;
    uint32_t old = 0;

    with_kernel();
    address_space_create(&space, &allocator, &kernel);

    uint32_t base = reserve(&space, 3 * PAGE);
    address_space_commit(&space, base, 2 * PAGE, PROTECT_RW, USER_RW);
    vm_lookup(&space.vm, base, &before, NULL);
    uint32_t frames = free_frames();

    host_expect("made no-access",
                address_space_protect(&space, base, PAGE, 0x01U, VmPageNoAccess | VmPageUser,
                                      &old) == RegionsOk &&
                    old == PROTECT_RW);
    host_expect("not present, frame kept", vm_lookup(&space.vm, base, &after, &flags) &&
                                               after == before && (flags & VmPagePresent) == 0);
    host_expect("made read-only", address_space_protect(&space, base, PAGE, PROTECT_RO, VmPageUser,
                                                        &old) == RegionsOk &&
                                      old == 0x01U);
    host_expect("present, not writable, the same frame",
                vm_lookup(&space.vm, base, &after, &flags) && after == before &&
                    flags == (VmPagePresent | VmPageUser));
    host_expect("the neighbour untouched", vm_lookup(&space.vm, base + PAGE, NULL, &flags) &&
                                               flags == (VmPagePresent | USER_RW));
    host_expect_u32("no frame taken or given", free_frames(), frames);

    old = 0x55;
    host_expect("a reserved page refused",
                address_space_protect(&space, base + 2 * PAGE, PAGE, PROTECT_RO, VmPageUser,
                                      &old) == RegionsInvalidAddress &&
                    old == 0x55);

    address_space_destroy(&space);
    physmap_set_offset(0);
}

/*
 * What drops a page's marks counts as a change: its flags rewritten, the page
 * decommitted or released. Committing fresh pages, or protecting a page as it
 * already is, does not (ADR-253).
 */
static void test_changes(void)
{
    AddressSpace space;
    uint32_t old = 0;

    with_kernel();
    address_space_create(&space, &allocator, &kernel);
    host_expect_u32("a new space has seen no change", space.changes, 0);

    uint32_t base = reserve(&space, 4 * PAGE);

    address_space_commit(&space, base, 2 * PAGE, PROTECT_RW, USER_RW);
    host_expect_u32("fresh pages are no change", space.changes, 0);
    address_space_protect(&space, base, PAGE, PROTECT_RW, USER_RW, &old);
    host_expect_u32("the same flags again are none", space.changes, 0);
    address_space_protect(&space, base, PAGE, PROTECT_RO, VmPageUser, &old);
    host_expect_u32("a page's flags rewritten is one", space.changes, 1);
    address_space_commit(&space, base, 3 * PAGE, PROTECT_RW, USER_RW);
    host_expect_u32("a commit over a page with other flags is one", space.changes, 2);
    address_space_decommit(&space, base + PAGE, PAGE);
    host_expect_u32("a decommit is one", space.changes, 3);
    address_space_release(&space, base);
    host_expect_u32("a release is one", space.changes, 4);

    address_space_destroy(&space);
    physmap_set_offset(0);
}

/*
 * The frames run out part way through: the commit fails, and none of the pages
 * it had already mapped stays mapped or keeps its frame.
 */
static void test_refused_commit(void)
{
    AddressSpace space;
    uint32_t frame;

    with_kernel();
    address_space_create(&space, &allocator, &kernel);

    uint32_t base = reserve(&space, 16 * PAGE);
    address_space_commit(&space, base + 4 * PAGE, PAGE, PROTECT_RW, USER_RW);

    /* Leave room for three more pages; the commit below wants fifteen. */
    while (free_frames() > 3) {
        frame_alloc(&allocator, &frame);
    }

    host_expect("refused", address_space_commit(&space, base, 16 * PAGE, PROTECT_RW, USER_RW) ==
                               RegionsNoMemory);
    host_expect_u32("every frame it took is back", free_frames(), 3);
    host_expect("no new page stays", !vm_lookup(&space.vm, base, NULL, NULL) &&
                                         !vm_lookup(&space.vm, base + 3 * PAGE, NULL, NULL));
    host_expect("the page committed before stays",
                vm_lookup(&space.vm, base + 4 * PAGE, NULL, NULL) &&
                    regions_is_committed(&space.regions, (PhysRange) {base + 4 * PAGE, PAGE}));

    physmap_set_offset(0);
}

/* Destroying a space that still has everything is what a process exit does. */
static void test_destroy_frees_everything(void)
{
    AddressSpace space;
    uint32_t image = 0;

    with_kernel();
    uint32_t baseline = free_frames();

    address_space_create(&space, &allocator, &kernel);
    address_space_reserve(&space, VM_USER_BASE, 3 * PAGE, RegionImage, PROTECT_RW, &image);
    address_space_commit(&space, image, 3 * PAGE, PROTECT_RW, USER_RW);

    uint32_t heap = reserve(&space, 64 * 1024);
    address_space_commit(&space, heap, 2 * PAGE, PROTECT_RW, USER_RW);

    /* Past the first table, so a second one has to go too. */
    uint32_t far = 0;
    address_space_reserve(&space, 0x01000000U, PAGE, RegionReservation, PROTECT_RW, &far);
    address_space_commit(&space, far, PAGE, PROTECT_RW, VmPageNoAccess | VmPageUser);

    host_expect("memory in use", free_frames() < baseline - 6);
    host_expect_u32("no page left behind", (uint32_t) address_space_destroy(&space), 0);
    host_expect_u32("every frame back", free_frames(), baseline);
    host_expect("the kernel's table survives", vm_lookup(&kernel, 0x00100000U, NULL, NULL));

    physmap_set_offset(0);
}

/*
 * Frames shared into a space stay their owner's: the space maps them where it
 * was asked, and gives them up, released or destroyed, without freeing one.
 */
static void test_share_keeps_its_frames(void)
{
    AddressSpace space;
    uint32_t frames[2];
    uint32_t found = 0;
    uint32_t flags = 0;
    uint32_t other = 0;
    PhysRange owned;

    with_kernel();
    uint32_t baseline = free_frames();

    phys_allocate_aligned_range(&allocator, 2 * PAGE, PAGE, &owned);
    frames[0] = owned.base;
    frames[1] = owned.base + PAGE;
    address_space_create(&space, &allocator, &kernel);
    uint32_t taken = free_frames();

    host_expect_u32(
        "a share at a reservation's start",
        address_space_share(&space, 0x01000000U, 2 * PAGE, owned.base, PROTECT_RW, USER_RW),
        RegionsOk);
    host_expect("its second page is the second frame",
                vm_lookup(&space.vm, 0x01001000U, &found, &flags) && found == frames[1] &&
                    (flags & USER_RW) == USER_RW);
    host_expect("committed, as far as the map can tell",
                regions_is_committed(&space.regions, (PhysRange) {0x01000000U, 2 * PAGE}));
    host_expect("no frame of the space's own taken but a page table and the map's tables",
                free_frames() + 1 + REGION_TABLE + RUN_TABLE >= taken && free_frames() <= taken);
    host_expect_u32("not on a reservation's start",
                    address_space_share(&space, 0x01020100U, PAGE, owned.base, PROTECT_RW, USER_RW),
                    RegionsInvalidAddress);
    address_space_reserve(&space, 0x02000000U, PAGE, RegionReservation, PROTECT_RW, &other);
    host_expect_u32("over another region",
                    address_space_share(&space, 0x02000000U, PAGE, owned.base, PROTECT_RW, USER_RW),
                    RegionsInvalidAddress);

    host_expect_u32("released", address_space_release(&space, 0x01000000U), RegionsOk);
    host_expect("unmapped", !vm_lookup(&space.vm, 0x01000000U, NULL, NULL));

    address_space_share(&space, 0x01000000U, 2 * PAGE, owned.base, PROTECT_RW, USER_RW);
    host_expect_u32("destroyed with nothing left behind", (uint32_t) address_space_destroy(&space),
                    0);
    host_expect_u32("the shared frames are still taken", free_frames(), baseline - 2);
    phys_release_range(&allocator, owned);
    host_expect_u32("until their owner gives them back", free_frames(), baseline);

    physmap_set_offset(0);
}

/*
 * A share placed where it fits (an exclusive program's screen buffers, ADR-415):
 * past what the space holds already, its frames in order, refused when the
 * arena has no room, and given back whole.
 */
static void test_share_anywhere(void)
{
    AddressSpace space;
    uint32_t found = 0;
    uint32_t flags = 0;
    uint32_t first = 0;
    uint32_t base = 0;
    uint32_t unused = 0;
    PhysRange owned;

    with_kernel();
    uint32_t baseline = free_frames();

    phys_allocate_aligned_range(&allocator, 2 * PAGE, PAGE, &owned);
    address_space_create(&space, &allocator, &kernel);
    address_space_reserve(&space, 0, PAGE, RegionReservation, PROTECT_RW, &first);

    host_expect_u32(
        "a share where it fits",
        address_space_share_anywhere(&space, 2 * PAGE, owned.base, PROTECT_RW, USER_RW, &base),
        RegionsOk);
    host_expect("not where the space already holds a region", base != 0 && base != first);
    host_expect("its second page is the second frame",
                vm_lookup(&space.vm, base + PAGE, &found, &flags) && found == owned.base + PAGE &&
                    (flags & USER_RW) == USER_RW);
    host_expect_u32(
        "nothing fits",
        address_space_share_anywhere(&space, 0x80000000U, owned.base, PROTECT_RW, USER_RW, &unused),
        RegionsNoMemory);
    host_expect_u32("released", address_space_release(&space, base), RegionsOk);
    host_expect("unmapped", !vm_lookup(&space.vm, base, NULL, NULL));
    address_space_destroy(&space);
    phys_release_range(&allocator, owned);
    host_expect_u32("nothing left behind", free_frames(), baseline);

    physmap_set_offset(0);
}

void test_address_space(void)
{
    test_commit_backs_each_page();
    test_no_access_commit();
    test_protect();
    test_changes();
    test_refused_commit();
    test_destroy_frees_everything();
    test_share_keeps_its_frames();
    test_share_anywhere();
}
