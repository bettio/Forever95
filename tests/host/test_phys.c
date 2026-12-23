/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "phys.h"

#define MIB (1024U * 1024U)

static PhysRange range_of(uint32_t base, uint32_t size)
{
    PhysRange range;
    range.base = base;
    range.size = size;

    return range;
}

/* One 64 MiB region starting at 1 MiB, which is the shape QEMU reports. */
static void with_one_region(PhysAllocator *allocator)
{
    phys_init(allocator);
    host_expect("add region",
                phys_add_usable_range(allocator, range_of(1 * MIB, 63 * MIB)) == PhysOk);
}

static void test_clipping(void)
{
    PhysAllocator allocator;
    phys_init(&allocator);

    /* Everything below 1 MiB belongs to the firmware. */
    host_expect("low memory dropped",
                phys_add_usable_range(&allocator, range_of(0, 0x9FC00)) == PhysNotManaged);
    host_expect("nothing usable yet", phys_available_count(&allocator) == 0);

    /* base + length is exactly 2^32 here, which must not wrap to zero. */
    host_expect("top of address space dropped",
                phys_add_usable_range(&allocator, range_of(0xFFFC0000U, 0x40000)) ==
                    PhysNotManaged);

    host_expect("above the supported RAM dropped",
                phys_add_usable_range(&allocator, range_of(512 * MIB, 512 * MIB)) ==
                    PhysNotManaged);
    host_expect("nothing usable above the cap", phys_available_count(&allocator) == 0);

    host_expect("straddling region clipped",
                phys_add_usable_range(&allocator, range_of(0, 2 * MIB)) == PhysOk);
    host_expect_u32("clipped base", allocator.usable[0].base, 1 * MIB);
    host_expect_u32("clipped size", allocator.usable[0].size, 1 * MIB);

    host_expect("region reaching past the cap clipped",
                phys_add_usable_range(&allocator, range_of(500 * MIB, 24 * MIB)) == PhysOk);
    host_expect_u32("ends at the cap", (uint32_t) range_end(allocator.usable[1]), 512 * MIB);
}

static void test_adjacent_regions_merge(void)
{
    PhysAllocator allocator;
    phys_init(&allocator);

    phys_add_usable_range(&allocator, range_of(1 * MIB, 1 * MIB));
    phys_add_usable_range(&allocator, range_of(2 * MIB, 1 * MIB));

    host_expect("adjacent regions merged", phys_available_count(&allocator) == 1);
    host_expect_u64("merged bytes", phys_available_bytes(&allocator), 2 * MIB);

    phys_add_usable_range(&allocator, range_of(8 * MIB, 1 * MIB));
    phys_reserve_range(&allocator, range_of(1 * MIB, 4096), PhysReserveExclusive);
    host_expect_u64("usable counts what is taken too", phys_usable_bytes(&allocator), 3 * MIB);
}

static void test_reserve_splits(void)
{
    PhysAllocator allocator;

    /* Out of the middle: one range becomes two. */
    with_one_region(&allocator);
    host_expect("reserve middle", phys_reserve_range(&allocator, range_of(4 * MIB, 1 * MIB),
                                                     PhysReserveExclusive) == PhysOk);
    host_expect("split in two", phys_available_count(&allocator) == 2);
    host_expect_u64("bytes after split", phys_available_bytes(&allocator), 62 * MIB);
    host_expect("hole is not available",
                !phys_is_range_available(&allocator, range_of(4 * MIB, 1 * MIB)));
    host_expect("hole is still usable",
                phys_is_range_usable(&allocator, range_of(4 * MIB, 1 * MIB)));

    /* Off the head: the range moves up, it does not split. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(1 * MIB, 1 * MIB), PhysReserveExclusive);
    host_expect("head stays one range", phys_available_count(&allocator) == 1);
    host_expect_u32("head moved up", allocator.available[0].base, 2 * MIB);

    /* Off the tail: the range shrinks. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(63 * MIB, 1 * MIB), PhysReserveExclusive);
    host_expect("tail stays one range", phys_available_count(&allocator) == 1);
    host_expect_u64("tail shrank", phys_available_bytes(&allocator), 62 * MIB);

    /* The whole thing: the range disappears. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(1 * MIB, 63 * MIB), PhysReserveExclusive);
    host_expect("whole region consumed", phys_available_count(&allocator) == 0);
    host_expect_u64("nothing left", phys_available_bytes(&allocator), 0);
}

static void test_release_merges(void)
{
    PhysAllocator allocator;

    /* Releasing the middle back must restore one range, not leave three. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(4 * MIB, 1 * MIB), PhysReserveExclusive);
    host_expect("release middle",
                phys_release_range(&allocator, range_of(4 * MIB, 1 * MIB)) == PhysOk);
    host_expect("merged back to one", phys_available_count(&allocator) == 1);
    host_expect_u64("all bytes back", phys_available_bytes(&allocator), 63 * MIB);

    /* Two reservations either side of a survivor, released in turn. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(4 * MIB, 1 * MIB), PhysReserveExclusive);
    phys_reserve_range(&allocator, range_of(6 * MIB, 1 * MIB), PhysReserveExclusive);
    host_expect("two holes", phys_available_count(&allocator) == 3);
    phys_release_range(&allocator, range_of(4 * MIB, 1 * MIB));
    host_expect("one hole left", phys_available_count(&allocator) == 2);
    phys_release_range(&allocator, range_of(6 * MIB, 1 * MIB));
    host_expect("three way merge", phys_available_count(&allocator) == 1);
    host_expect_u64("all bytes back again", phys_available_bytes(&allocator), 63 * MIB);

    /* Filling a gap must coalesce with the neighbour on each side. */
    with_one_region(&allocator);
    phys_reserve_range(&allocator, range_of(4 * MIB, 2 * MIB), PhysReserveExclusive);
    phys_release_range(&allocator, range_of(4 * MIB, 1 * MIB));
    host_expect("partial release does not merge", phys_available_count(&allocator) == 2);
    phys_release_range(&allocator, range_of(5 * MIB, 1 * MIB));
    host_expect("gap filled and merged", phys_available_count(&allocator) == 1);
}

static void test_reservation_modes(void)
{
    PhysAllocator allocator;
    with_one_region(&allocator);

    PhysRange kernel = range_of(1 * MIB, 0x8D14);

    host_expect("first reserve",
                phys_reserve_range(&allocator, kernel, PhysReserveExclusive) == PhysOk);
    host_expect("double reserve refused",
                phys_reserve_range(&allocator, kernel, PhysReserveExclusive) == PhysConflict);

    /* The kernel stack lives inside the kernel image, so claiming it again
     * has to be allowed and has to change nothing. */
    size_t before = phys_available_count(&allocator);
    uint64_t bytes_before = phys_available_bytes(&allocator);
    host_expect("claim over a reservation",
                phys_reserve_range(&allocator, range_of(1 * MIB + 0x4000, 0x4000),
                                   PhysReserveClaim) == PhysOk);
    host_expect("claim changed nothing", phys_available_count(&allocator) == before);
    host_expect_u64("claim moved no bytes", phys_available_bytes(&allocator), bytes_before);

    /* Half inside a reservation is refused whole: the set must not change. */
    before = phys_available_count(&allocator);
    bytes_before = phys_available_bytes(&allocator);
    host_expect("partial overlap refused",
                phys_reserve_range(&allocator, range_of(1 * MIB + 0x8000, 0x2000),
                                   PhysReserveExclusive) == PhysConflict);
    host_expect("refusal left the set alone", phys_available_count(&allocator) == before);
    host_expect_u64("refusal moved no bytes", phys_available_bytes(&allocator), bytes_before);
}

static void test_unmanaged_and_invalid(void)
{
    PhysAllocator allocator;
    with_one_region(&allocator);

    /* Firmware memory below 1 MiB is not ours to reserve or to refuse. */
    host_expect("reserve below the floor", phys_reserve_range(&allocator, range_of(0x9000, 0x1000),
                                                              PhysReserveClaim) == PhysNotManaged);
    host_expect("release below the floor",
                phys_release_range(&allocator, range_of(0x9000, 0x1000)) == PhysNotManaged);

    /* Running off the end of RAM is a conflict, not a success. */
    host_expect("straddling the end of RAM",
                phys_reserve_range(&allocator, range_of(63 * MIB, 2 * MIB), PhysReserveExclusive) ==
                    PhysConflict);

    host_expect("double release",
                phys_release_range(&allocator, range_of(4 * MIB, 1 * MIB)) == PhysNotReserved);

    host_expect("empty range", phys_reserve_range(&allocator, range_of(4 * MIB, 0),
                                                  PhysReserveExclusive) == PhysInvalidRange);
    host_expect("range wrapping the address space",
                phys_reserve_range(&allocator, range_of(0xFFFFFF00U, 0x200),
                                   PhysReserveExclusive) == PhysInvalidRange);
}

static void test_allocation(void)
{
    PhysAllocator allocator;
    PhysRange got;

    with_one_region(&allocator);

    host_expect("zero size",
                phys_allocate_aligned_range(&allocator, 0, 0x1000, &got) == PhysInvalidRange);
    host_expect("zero alignment",
                phys_allocate_aligned_range(&allocator, 0x1000, 0, &got) == PhysInvalidRange);
    host_expect("alignment not a power of two",
                phys_allocate_aligned_range(&allocator, 0x1000, 3, &got) == PhysInvalidRange);

    size_t before = phys_available_count(&allocator);
    uint64_t bytes_before = phys_available_bytes(&allocator);

    host_expect("allocate a page",
                phys_allocate_aligned_range(&allocator, 0x1000, 0x1000, &got) == PhysOk);
    host_expect("allocation is aligned", (got.base & 0xFFF) == 0);
    host_expect_u32("allocation is the size asked for", got.size, 0x1000);
    host_expect("allocation is no longer available", !phys_is_range_available(&allocator, got));
    host_expect("allocation is usable memory", phys_is_range_usable(&allocator, got));

    /* Highest fit: allocations stay away from where PE images want to load. */
    host_expect("allocated from the top", got.base > 32 * MIB);

    host_expect("release the allocation", phys_release_range(&allocator, got) == PhysOk);
    host_expect("release restored the shape", phys_available_count(&allocator) == before);
    host_expect_u64("release restored the bytes", phys_available_bytes(&allocator), bytes_before);

    host_expect("allocation larger than memory",
                phys_allocate_aligned_range(&allocator, 64 * MIB, 0x1000, &got) == PhysNoMemory);
}

/* What an ISA device reaches: the highest fit below the limit, never past it. */
static void test_allocation_below(void)
{
    PhysAllocator allocator;
    PhysRange first;
    PhysRange second;
    PhysRange got;

    with_one_region(&allocator);

    host_expect("allocate below 16 MiB",
                phys_allocate_aligned_range_below(&allocator, 0x10000, 0x10000, 16 * MIB, &first) ==
                    PhysOk);
    host_expect_u32("the highest fit below it", (uint32_t) first.base, 16 * MIB - 0x10000);
    host_expect("the next below that",
                phys_allocate_aligned_range_below(&allocator, 0x20000, 0x20000, 16 * MIB,
                                                  &second) == PhysOk);
    host_expect_u32("aligned to its own size", (uint32_t) second.base, 16 * MIB - 0x40000);
    host_expect("a limit inside a range ends it there",
                phys_allocate_aligned_range_below(&allocator, 0x1000, 0x1000, 2 * MIB + 0x800,
                                                  &got) == PhysOk &&
                    got.base == 2 * MIB - 0x1000);
    host_expect("nothing below the memory",
                phys_allocate_aligned_range_below(&allocator, 0x1000, 0x1000, 1 * MIB, &got) ==
                    PhysNoMemory);
    host_expect("nothing that big below the limit",
                phys_allocate_aligned_range_below(&allocator, 16 * MIB, 0x1000, 16 * MIB, &got) ==
                    PhysNoMemory);
    host_expect("no limit is the highest fit of all",
                phys_allocate_aligned_range_below(&allocator, 0x1000, 0x1000, UINT64_MAX, &got) ==
                        PhysOk &&
                    got.base == 64 * MIB - 0x1000);
}

/*
 * A range aligned to a frame is whole frames, whatever was asked: a picture of
 * some bytes, and hundreds of them, leave no scraps between them, which would
 * each take an entry of the free set and at last lose memory given back.
 */
static void test_whole_frames(void)
{
    static PhysRange pictures[1000];
    PhysAllocator allocator;
    PhysRange small;
    bool whole = true;
    bool back = true;

    with_one_region(&allocator);

    uint64_t bytes = phys_available_bytes(&allocator);

    for (uint32_t i = 0; i < 1000; i++) {
        whole = whole &&
                phys_allocate_aligned_range(&allocator, 1 + i, 0x1000, &pictures[i]) == PhysOk &&
                pictures[i].size == 0x1000;
    }
    host_expect("a picture of some bytes takes a frame", whole);
    host_expect_u64("no scrap between a thousand", phys_available_count(&allocator), 1);
    for (uint32_t i = 0; i < 1000; i += 2) {
        back = back && phys_release_range(&allocator, pictures[i]) == PhysOk;
    }
    host_expect("every other one given back", back);
    for (uint32_t i = 1; i < 1000; i += 2) {
        back = back && phys_release_range(&allocator, pictures[i]) == PhysOk;
    }
    host_expect("and the rest", back);
    host_expect_u64("every byte there again", phys_available_bytes(&allocator), bytes);

    host_expect("one byte past a frame is two frames",
                phys_allocate_aligned_range(&allocator, 0x1001, 0x1000, &small) == PhysOk &&
                    small.size == 0x2000);
    host_expect("a smaller alignment keeps its size",
                phys_allocate_aligned_range(&allocator, 0x123, 0x10, &small) == PhysOk &&
                    small.size == 0x123);
    host_expect("no size past the last frame",
                phys_allocate_aligned_range(&allocator, 0xFFFFF001U, 0x1000, &small) ==
                    PhysNoMemory);
}

/*
 * The free set is the allocator's only state, so running out of room for it
 * has to be reported rather than silently dropping a reservation.
 */
static void test_metadata_exhaustion(void)
{
    PhysAllocator allocator;
    with_one_region(&allocator);

    phys_error_t error = PhysOk;
    for (uint32_t i = 0; i < PHYS_AVAILABLE_CAPACITY + 8 && error == PhysOk; i++) {
        error = phys_reserve_range(&allocator, range_of(2 * MIB + (i * 0x2000), 0x1000),
                                   PhysReserveExclusive);
    }

    host_expect("metadata exhaustion reported", error == PhysNoMetadataSpace);
    host_expect("set stayed inside its capacity",
                phys_available_count(&allocator) <= PHYS_AVAILABLE_CAPACITY);
}

/*
 * A reservation that starts and ends mid-page leaves partial pages free on
 * either side of it, and those are bytes but not frames.
 */
static void test_free_frames(void)
{
    PhysAllocator allocator;
    phys_init(&allocator);
    phys_add_usable_range(&allocator, range_of(0x100800, 0x3000));

    host_expect_u64("only whole frames count", phys_free_frames(&allocator), 2);

    with_one_region(&allocator);
    host_expect_u64("a whole region", phys_free_frames(&allocator), 63 * MIB / 0x1000);

    host_expect("reserve mid-page", phys_reserve_range(&allocator, range_of(0x200800, 0x1000),
                                                       PhysReserveExclusive) == PhysOk);
    host_expect_u64("two frames touched", phys_free_frames(&allocator), 63 * MIB / 0x1000 - 2);

    host_expect("release", phys_release_range(&allocator, range_of(0x200800, 0x1000)) == PhysOk);
    host_expect_u64("all frames back", phys_free_frames(&allocator), 63 * MIB / 0x1000);
}

void test_phys(void)
{
    test_clipping();
    test_adjacent_regions_merge();
    test_reserve_splits();
    test_release_merges();
    test_reservation_modes();
    test_unmanaged_and_invalid();
    test_allocation();
    test_allocation_below();
    test_whole_frames();
    test_metadata_exhaustion();
    test_free_frames();
}
