/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "phys.h"
#include "regions.h"

#define MIB (1024U * 1024U)
#define KIB 1024U

/* Up to this many ranges reported by one commit. */
#define RECORDED_CAPACITY 8

typedef struct
{
    PhysRange ranges[RECORDED_CAPACITY];
    size_t len;
} Recorded;

static PhysRange range_of(uint32_t base, uint32_t size)
{
    PhysRange range;
    range.base = base;
    range.size = size;

    return range;
}

static void record_released(PhysRange range, void *context)
{
    Recorded *recorded = context;

    if (recorded->len < RECORDED_CAPACITY) {
        recorded->ranges[recorded->len] = range;
    }
    recorded->len++;
}

static bool record(PhysRange range, void *context)
{
    record_released(range, context);

    return true;
}

/* Accepts the first range it is given and refuses the next. */
static bool refuse_second(PhysRange range, void *context)
{
    record_released(range, context);

    return ((Recorded *) context)->len < 2;
}

/* One 64 MiB region starting at 1 MiB, which is the shape QEMU reports. */
static void with_memory(PhysAllocator *allocator, RegionMap *map)
{
    phys_init(allocator);
    phys_add_usable_range(allocator, range_of(1 * MIB, 63 * MIB));
    regions_init(map, allocator);
}

static void test_reserve_alignment(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t base = 0;
    host_expect("reserve anywhere", regions_reserve(&map, 0, 5000, &base) == RegionsOk);
    host_expect_u32("anywhere is 64 KiB aligned", base % REGIONS_GRANULARITY, 0);
    host_expect_u32("size rounded to pages", regions_lookup(&map, base)->range.size, 8 * KIB);

    uint32_t second = 0;
    host_expect("second reservation", regions_reserve(&map, 0, 1, &second) == RegionsOk);
    host_expect_u32("second is 64 KiB aligned", second % REGIONS_GRANULARITY, 0);
    host_expect("second does not overlap the first",
                second + REGIONS_PAGE_SIZE <= base || second >= base + 8 * KIB);

    uint32_t placed = 0;
    host_expect("reserve at an address",
                regions_reserve(&map, 0x00812345, 0x100, &placed) == RegionsOk);
    host_expect_u32("address rounded down to 64 KiB", placed, 0x00810000);
    host_expect_u32("end rounded up to a page", regions_lookup(&map, placed)->range.size, 0x3000);
    host_expect("reservation is not committed",
                !regions_is_committed(&map, range_of(placed, REGIONS_PAGE_SIZE)));
}

static void test_commit_reports_new_pages_only(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t base = 0;
    regions_reserve(&map, 0, 16 * KIB, &base);

    Recorded recorded = {0};
    host_expect("commit second page",
                regions_commit(&map, base + 0x1800, 0x10, record, &recorded) == RegionsOk);
    host_expect("one range reported", recorded.len == 1);
    host_expect_u32("rounded down to its page", recorded.ranges[0].base, base + 0x1000);
    host_expect_u32("one page", recorded.ranges[0].size, REGIONS_PAGE_SIZE);

    recorded.len = 0;
    host_expect("recommit same page",
                regions_commit(&map, base + 0x1000, 0x1000, record, &recorded) == RegionsOk);
    host_expect("already committed page not reported", recorded.len == 0);

    /* Pages 0 and 2-3 are new, page 1 is not, so exactly two gaps come back. */
    recorded.len = 0;
    host_expect("commit whole reservation",
                regions_commit(&map, base, 16 * KIB, record, &recorded) == RegionsOk);
    host_expect("two gaps reported", recorded.len == 2);
    host_expect_u32("first gap base", recorded.ranges[0].base, base);
    host_expect_u32("first gap size", recorded.ranges[0].size, REGIONS_PAGE_SIZE);
    host_expect_u32("second gap base", recorded.ranges[1].base, base + 0x2000);
    host_expect_u32("second gap size", recorded.ranges[1].size, 0x2000);
    host_expect("all committed", regions_is_committed(&map, range_of(base, 16 * KIB)));
}

static void test_decommit(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t base = 0;
    Recorded recorded = {0};
    regions_reserve(&map, 0, 16 * KIB, &base);
    regions_commit(&map, base, 16 * KIB, record, &recorded);

    recorded.len = 0;
    host_expect("decommit middle page", regions_decommit(&map, base + 0x1000, 0x1000,
                                                         record_released, &recorded) == RegionsOk);
    host_expect("the decommitted page reported", recorded.len == 1 &&
                                                     recorded.ranges[0].base == base + 0x1000 &&
                                                     recorded.ranges[0].size == REGIONS_PAGE_SIZE);
    host_expect("middle page back to reserved",
                !regions_is_committed(&map, range_of(base + 0x1000, 0x1000)));
    host_expect("neighbours still committed",
                regions_is_committed(&map, range_of(base, 0x1000)) &&
                    regions_is_committed(&map, range_of(base + 0x2000, 0x2000)));
    host_expect("reservation survives decommit", regions_lookup(&map, base + 0x1000) != NULL);

    recorded.len = 0;
    regions_commit(&map, base, 16 * KIB, record, &recorded);
    host_expect("recommit reports only the decommitted page",
                recorded.len == 1 && recorded.ranges[0].base == base + 0x1000);

    regions_decommit(&map, base + 0x1000, 0x1000, record_released, &recorded);
    recorded.len = 0;
    host_expect("decommit across a hole",
                regions_decommit(&map, base, 16 * KIB, record_released, &recorded) == RegionsOk);
    host_expect("only committed pages reported", recorded.len == 2);
    host_expect_u32("first committed run", recorded.ranges[0].base, base);
    host_expect_u32("first run size", recorded.ranges[0].size, REGIONS_PAGE_SIZE);
    host_expect_u32("second committed run", recorded.ranges[1].base, base + 0x2000);
    host_expect_u32("second run size", recorded.ranges[1].size, 0x2000);

    recorded.len = 0;
    regions_decommit(&map, base, 16 * KIB, record_released, &recorded);
    host_expect("nothing committed, nothing reported", recorded.len == 0);
}

static void test_refused_commit(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t base = 0;
    Recorded recorded = {0};
    regions_reserve(&map, 0, 16 * KIB, &base);
    regions_commit(&map, base + 0x1000, 0x1000, record, &recorded);

    recorded.len = 0;
    host_expect("refused commit fails",
                regions_commit(&map, base, 16 * KIB, refuse_second, &recorded) == RegionsNoMemory);
    host_expect("both gaps were offered", recorded.len == 2);
    host_expect("no new page committed",
                !regions_is_committed(&map, range_of(base, 0x1000)) &&
                    !regions_is_committed(&map, range_of(base + 0x2000, 0x1000)));
    host_expect("the page committed before stays",
                regions_is_committed(&map, range_of(base + 0x1000, 0x1000)));
}

static void test_release_restores_memory(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint64_t before = phys_available_bytes(&allocator);
    size_t fragments = phys_available_count(&allocator);

    uint32_t base = 0;
    Recorded recorded = {0};
    regions_reserve(&map, 0, 64 * KIB, &base);
    regions_commit(&map, base, 64 * KIB, record, &recorded);
    host_expect("reservation takes memory", phys_available_bytes(&allocator) < before);

    recorded.len = 0;
    host_expect("release", regions_release(&map, base, record_released, &recorded) == RegionsOk);
    host_expect("its committed pages reported", recorded.len == 1 &&
                                                    recorded.ranges[0].base == base &&
                                                    recorded.ranges[0].size == 64 * KIB);
    host_expect_u64("every byte returned", phys_available_bytes(&allocator), before);
    host_expect("no fragment left behind", phys_available_count(&allocator) == fragments);
    host_expect("region gone", regions_lookup(&map, base) == NULL);
    host_expect("committed pages gone",
                !regions_is_committed(&map, range_of(base, REGIONS_PAGE_SIZE)));

    uint32_t again = 0;
    host_expect("same address reservable again",
                regions_reserve(&map, base, 64 * KIB, &again) == RegionsOk && again == base);
}

static void test_refusals(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t base = 0;
    uint32_t other = 0;
    Recorded recorded = {0};
    regions_reserve(&map, 0, 64 * KIB, &base);
    regions_reserve(&map, 0, 64 * KIB, &other);

    host_expect("reserve over a reservation",
                regions_reserve(&map, base, 1, &other) == RegionsInvalidAddress);
    host_expect("reserve outside memory",
                regions_reserve(&map, 0x80000000U, 1, &other) == RegionsInvalidAddress);
    host_expect("reserve running past 4 GiB",
                regions_reserve(&map, 0xFFFF0000U, 0x20000, &other) == RegionsInvalidAddress);
    host_expect("reserve more than there is",
                regions_reserve(&map, 0, 0x7FFF0000U, &other) == RegionsNoMemory);

    host_expect("commit unreserved memory", regions_commit(&map, 0x00200000, 0x1000, record,
                                                           &recorded) == RegionsInvalidAddress);
    host_expect("commit running off the end of a reservation",
                regions_commit(&map, base + 60 * KIB, 8 * KIB, record, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("nothing reported for a refused commit", recorded.len == 0);
    host_expect("decommit unreserved memory",
                regions_decommit(&map, 0x00200000, 0x1000, record_released, &recorded) ==
                    RegionsInvalidAddress);

    host_expect("release inside a reservation",
                regions_release(&map, base + REGIONS_PAGE_SIZE, record_released, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("release unreserved memory", regions_release(&map, 0x00200000, record_released,
                                                             &recorded) == RegionsInvalidAddress);
    host_expect("refused release keeps the reservation", regions_lookup(&map, base) != NULL);
}

static void test_table_exhaustion(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    uint32_t first = 0;
    uint32_t base = 0;
    Recorded recorded = {0};
    regions_reserve(&map, 0, 1, &first);
    for (int i = 1; i < REGIONS_CAPACITY; i++) {
        regions_reserve(&map, 0, 1, &base);
    }

    uint64_t before = phys_available_bytes(&allocator);
    host_expect("full table refuses", regions_reserve(&map, 0, 1, &base) == RegionsNoMemory);
    host_expect_u64("refusal takes no memory", phys_available_bytes(&allocator), before);
    host_expect("live region untouched", regions_lookup(&map, first) != NULL);

    host_expect("release frees a slot",
                regions_release(&map, first, record_released, &recorded) == RegionsOk);
    host_expect("slot reusable", regions_reserve(&map, 0, 1, &base) == RegionsOk);
}

/*
 * ADR-011, and the only place it can be seen. In a real boot the loader already
 * holds the image in the physical allocator, so a program probing its own base
 * is refused whether or not the image was registered here. Seeding an image
 * the allocator does not hold is what shows the registration itself keeps
 * reservations off it.
 */
static void test_image_is_never_handed_out(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    /* The top of memory, where highest-fit placement would go first. */
    PhysRange image = range_of(63 * MIB, 1 * MIB);
    host_expect("image not held yet", phys_is_range_available(&allocator, image));
    host_expect("add image", regions_add_image(&map, image) == RegionsOk);
    host_expect("image now held", !phys_is_range_available(&allocator, image));
    host_expect("image is a region", regions_lookup(&map, image.base)->kind == RegionImage);

    uint32_t base = 0;
    host_expect("reserve anywhere", regions_reserve(&map, 0, 64 * KIB, &base) == RegionsOk);
    host_expect("placed below the image", base + 64 * KIB <= image.base);
    host_expect("reserve over the image",
                regions_reserve(&map, image.base, 1, &base) == RegionsInvalidAddress);

    Recorded recorded = {0};
    host_expect("image cannot be committed", regions_commit(&map, image.base, 0x1000, record,
                                                            &recorded) == RegionsInvalidAddress);
    host_expect("image cannot be decommitted",
                regions_decommit(&map, image.base, 0x1000, record_released, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("image cannot be released", regions_release(&map, image.base, record_released,
                                                            &recorded) == RegionsInvalidAddress);

    /* The real boot: the loader holds it already, and claiming again is fine. */
    RegionMap again;
    regions_init(&again, &allocator);
    host_expect("add image already held", regions_add_image(&again, image) == RegionsOk);
}

/* FreeLibrary: the record goes, and the memory is the loader's to give back. */
static void test_image_removed(void)
{
    PhysAllocator allocator;
    RegionMap map;
    with_memory(&allocator, &map);

    PhysRange image = range_of(32 * MIB, 64 * KIB);
    uint32_t base = 0;

    host_expect("add image", regions_add_image(&map, image) == RegionsOk);
    host_expect("reserve beside it", regions_reserve(&map, 0, 64 * KIB, &base) == RegionsOk);
    host_expect("a reservation is not an image",
                regions_remove_image(&map, base) == RegionsInvalidAddress);
    host_expect("inside an image is not its base",
                regions_remove_image(&map, image.base + 0x1000) == RegionsInvalidAddress);
    host_expect("remove image", regions_remove_image(&map, image.base) == RegionsOk);
    host_expect("no longer a region", regions_lookup(&map, image.base) == NULL);
    host_expect("the reservation stays", regions_lookup(&map, base) != NULL);
    host_expect("removed once", regions_remove_image(&map, image.base) == RegionsInvalidAddress);
    host_expect("the memory is still held", !phys_is_range_available(&allocator, image));

    host_expect("the loader gives it back", phys_release_range(&allocator, image) == PhysOk);
    host_expect("then it can be reserved",
                regions_reserve(&map, image.base, 64 * KIB, &base) == RegionsOk &&
                    base == image.base);
}

void test_regions(void)
{
    test_image_removed();
    test_reserve_alignment();
    test_commit_reports_new_pages_only();
    test_decommit();
    test_refused_commit();
    test_release_restores_memory();
    test_refusals();
    test_table_exhaustion();
    test_image_is_never_handed_out();
}
