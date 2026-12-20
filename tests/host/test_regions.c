/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdlib.h>
#include <string.h>

#include "regions.h"

#define KIB 1024U

/* The private arena, as a process has it (ADR-054). */
#define ARENA_BASE 0x00400000U
#define ARENA_LIMIT 0x80000000U

/* Opaque to the map; only told apart. */
#define PROTECT_A 0x04U
#define PROTECT_B 0x02U

/* Up to this many ranges reported by one commit. */
#define RECORDED_CAPACITY 8

typedef struct
{
    PhysRange ranges[RECORDED_CAPACITY];
    uint32_t protections[RECORDED_CAPACITY];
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

static bool record(PhysRange range, uint32_t protection, void *context)
{
    Recorded *recorded = context;

    if (recorded->len < RECORDED_CAPACITY) {
        recorded->protections[recorded->len] = protection;
    }
    record_released(range, context);

    return true;
}

/* Accepts the first range it is given and refuses the next. */
static bool refuse_second(PhysRange range, uint32_t protection, void *context)
{
    record(range, protection, context);

    return ((Recorded *) context)->len < 2;
}

/*
 * Room for a map's tables from the host's heap, each table up to limit bytes
 * (0 for no limit), counting what it holds so that a finished map can be seen
 * to have given it all back.
 */
typedef struct
{
    size_t limit;
    size_t held;
} Room;

static Room unlimited;

static void *host_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    Room *room = context;

    if (bytes == 0) {
        free(old);
        room->held -= old_bytes;
        return NULL;
    }
    if (room->limit != 0 && bytes > room->limit) {
        return NULL;
    }

    unsigned char *grown = realloc(old, bytes);

    if (grown == NULL) {
        return NULL;
    }
    memset(grown + old_bytes, 0, bytes - old_bytes);
    room->held += bytes - old_bytes;
    *size_out = bytes;

    return grown;
}

static void with_arena(RegionMap *map)
{
    regions_init(map, ARENA_BASE, ARENA_LIMIT, host_room, &unlimited);
}

static uint32_t reserve(RegionMap *map, uint32_t address, uint32_t size)
{
    uint32_t base = 0;

    regions_reserve(map, address, size, RegionReservation, PROTECT_A, &base);

    return base;
}

static void test_reserve_placement(void)
{
    RegionMap map;
    with_arena(&map);

    uint32_t base = 0;
    host_expect("reserve anywhere",
                regions_reserve(&map, 0, 5000, RegionReservation, PROTECT_B, &base) == RegionsOk);
    host_expect_u32("the lowest slot of the arena", base, ARENA_BASE);
    host_expect_u32("size rounded to pages", regions_lookup(&map, base)->range.size, 8 * KIB);
    host_expect_u32("its protection kept", regions_lookup(&map, base)->protection, PROTECT_B);
    host_expect("a reservation", regions_lookup(&map, base)->kind == RegionReservation);

    host_expect_u32("the next granularity boundary", reserve(&map, 0, 1),
                    ARENA_BASE + REGIONS_GRANULARITY);

    uint32_t placed = 0;
    host_expect("reserve at an address", regions_reserve(&map, 0x00812345, 0x100, RegionReservation,
                                                         PROTECT_A, &placed) == RegionsOk);
    host_expect_u32("address rounded down to 64 KiB", placed, 0x00810000);
    host_expect_u32("end rounded up to a page", regions_lookup(&map, placed)->range.size, 0x3000);
    host_expect("reservation is not committed",
                !regions_is_committed(&map, range_of(placed, REGIONS_PAGE_SIZE)));

    /* The first two slots are taken and the third is free. */
    host_expect_u32("a hole is found again", reserve(&map, 0, 64 * KIB),
                    ARENA_BASE + 2 * REGIONS_GRANULARITY);
    host_expect_u32("a larger one goes past what does not fit", reserve(&map, 0, 0x100000),
                    ARENA_BASE + 3 * REGIONS_GRANULARITY);
}

static void test_lowest_fit_reuses_a_hole(void)
{
    RegionMap map;
    Recorded recorded = {0};
    with_arena(&map);

    reserve(&map, 0, 64 * KIB);
    uint32_t middle = reserve(&map, 0, 64 * KIB);
    reserve(&map, 0, 64 * KIB);

    regions_release(&map, middle, record_released, &recorded);

    host_expect_u32("the released slot is the lowest", reserve(&map, 0, 1), middle);
    host_expect_u32("something bigger goes above everything", reserve(&map, 0, 128 * KIB),
                    ARENA_BASE + 3 * REGIONS_GRANULARITY);
}

static void test_commit_reports_new_pages_only(void)
{
    RegionMap map;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);

    Recorded recorded = {0};
    host_expect("commit second page", regions_commit(&map, base + 0x1800, 0x10, PROTECT_A, record,
                                                     &recorded) == RegionsOk);
    host_expect("one range reported", recorded.len == 1);
    host_expect_u32("rounded down to its page", recorded.ranges[0].base, base + 0x1000);
    host_expect_u32("one page", recorded.ranges[0].size, REGIONS_PAGE_SIZE);
    host_expect_u32("with its protection", recorded.protections[0], PROTECT_A);

    recorded.len = 0;
    host_expect("recommit same page", regions_commit(&map, base + 0x1000, 0x1000, PROTECT_A, record,
                                                     &recorded) == RegionsOk);
    host_expect("already committed page not reported", recorded.len == 0);

    /* Pages 0 and 2-3 are new, page 1 is not, so exactly two gaps come back. */
    recorded.len = 0;
    host_expect("commit whole reservation",
                regions_commit(&map, base, 16 * KIB, PROTECT_A, record, &recorded) == RegionsOk);
    host_expect("two gaps reported", recorded.len == 2);
    host_expect_u32("first gap base", recorded.ranges[0].base, base);
    host_expect_u32("first gap size", recorded.ranges[0].size, REGIONS_PAGE_SIZE);
    host_expect_u32("second gap base", recorded.ranges[1].base, base + 0x2000);
    host_expect_u32("second gap size", recorded.ranges[1].size, 0x2000);
    host_expect("all committed", regions_is_committed(&map, range_of(base, 16 * KIB)));
    host_expect_u32("one run", (uint32_t) map.committed_len, 1);
}

/* A recommit keeps the pages and gives them the new protection. */
static void test_recommit_changes_protection(void)
{
    RegionMap map;
    Recorded recorded = {0};
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);
    regions_commit(&map, base, 16 * KIB, PROTECT_A, record, &recorded);

    recorded.len = 0;
    host_expect("recommit the middle", regions_commit(&map, base + 0x1000, 0x2000, PROTECT_B,
                                                      record, &recorded) == RegionsOk);
    host_expect("nothing new reported", recorded.len == 0);
    host_expect_u32("split into three runs", (uint32_t) map.committed_len, 3);
    host_expect("the middle run has the new protection",
                map.committed[1].range.base == base + 0x1000 &&
                    map.committed[1].range.size == 0x2000 &&
                    map.committed[1].protection == PROTECT_B);
    host_expect("the ends keep theirs", map.committed[0].protection == PROTECT_A &&
                                            map.committed[2].protection == PROTECT_A);

    regions_commit(&map, base, 16 * KIB, PROTECT_A, record, &recorded);
    host_expect_u32("the same protection merges back", (uint32_t) map.committed_len, 1);
}

static void test_decommit(void)
{
    RegionMap map;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);
    Recorded recorded = {0};
    regions_commit(&map, base, 16 * KIB, PROTECT_A, record, &recorded);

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
    host_expect("a span across the hole is not committed",
                !regions_is_committed(&map, range_of(base, 16 * KIB)));
    host_expect("reservation survives decommit", regions_lookup(&map, base + 0x1000) != NULL);

    recorded.len = 0;
    regions_commit(&map, base, 16 * KIB, PROTECT_A, record, &recorded);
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
    RegionMap map;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);
    Recorded recorded = {0};
    regions_commit(&map, base + 0x1000, 0x1000, PROTECT_A, record, &recorded);

    recorded.len = 0;
    host_expect("refused commit fails",
                regions_commit(&map, base, 16 * KIB, PROTECT_B, refuse_second, &recorded) ==
                    RegionsNoMemory);
    host_expect("both gaps were offered", recorded.len == 2);
    host_expect("no new page committed",
                !regions_is_committed(&map, range_of(base, 0x1000)) &&
                    !regions_is_committed(&map, range_of(base + 0x2000, 0x1000)));
    host_expect("the page committed before stays, as it was",
                regions_is_committed(&map, range_of(base + 0x1000, 0x1000)) &&
                    map.committed_len == 1 && map.committed[0].protection == PROTECT_A);
}

static void test_release(void)
{
    RegionMap map;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 64 * KIB);
    Recorded recorded = {0};
    regions_commit(&map, base, 64 * KIB, PROTECT_A, record, &recorded);

    recorded.len = 0;
    host_expect("release", regions_release(&map, base, record_released, &recorded) == RegionsOk);
    host_expect("its committed pages reported", recorded.len == 1 &&
                                                    recorded.ranges[0].base == base &&
                                                    recorded.ranges[0].size == 64 * KIB);
    host_expect("region gone", regions_lookup(&map, base) == NULL);
    host_expect("committed pages gone",
                !regions_is_committed(&map, range_of(base, REGIONS_PAGE_SIZE)) &&
                    map.committed_len == 0);

    uint32_t again = 0;
    host_expect("same address reservable again",
                regions_reserve(&map, base, 64 * KIB, RegionReservation, PROTECT_A, &again) ==
                        RegionsOk &&
                    again == base);
}

/*
 * Two neighbours committed alike are one run, so releasing either cuts the run
 * at the edge between them and leaves the other's pages committed.
 */
static void test_release_between_neighbours(void)
{
    RegionMap map;
    Recorded recorded = {0};
    with_arena(&map);

    uint32_t first = reserve(&map, 0, 64 * KIB);
    uint32_t second = reserve(&map, 0, 64 * KIB);
    uint32_t third = reserve(&map, 0, 64 * KIB);
    regions_commit(&map, first, 64 * KIB, PROTECT_A, record, &recorded);
    regions_commit(&map, second, 64 * KIB, PROTECT_A, record, &recorded);
    regions_commit(&map, third, 64 * KIB, PROTECT_A, record, &recorded);
    host_expect_u32("one run across three regions", (uint32_t) map.committed_len, 1);

    recorded.len = 0;
    host_expect("release the middle",
                regions_release(&map, second, record_released, &recorded) == RegionsOk);
    host_expect("only its own pages reported", recorded.len == 1 &&
                                                   recorded.ranges[0].base == second &&
                                                   recorded.ranges[0].size == 64 * KIB);
    host_expect("the neighbours stay committed",
                regions_is_committed(&map, range_of(first, 64 * KIB)) &&
                    regions_is_committed(&map, range_of(third, 64 * KIB)) &&
                    map.committed_len == 2);
}

static void test_refusals(void)
{
    RegionMap map;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 64 * KIB);
    uint32_t other = 0;
    Recorded recorded = {0};
    reserve(&map, 0, 64 * KIB);

    host_expect("reserve over a reservation",
                regions_reserve(&map, base, 1, RegionReservation, PROTECT_A, &other) ==
                    RegionsInvalidAddress);
    host_expect("reserve below the arena",
                regions_reserve(&map, 0x00200000, 1, RegionReservation, PROTECT_A, &other) ==
                    RegionsInvalidAddress);
    host_expect("reserve at the arena's end",
                regions_reserve(&map, ARENA_LIMIT, 1, RegionReservation, PROTECT_A, &other) ==
                    RegionsInvalidAddress);
    host_expect("reserve running past the arena",
                regions_reserve(&map, ARENA_LIMIT - 0x10000, 0x20000, RegionReservation, PROTECT_A,
                                &other) == RegionsInvalidAddress);
    host_expect("reserve running past 4 GiB",
                regions_reserve(&map, 0xFFFF0000U, 0x20000, RegionReservation, PROTECT_A, &other) ==
                    RegionsInvalidAddress);
    host_expect("reserve more than there is",
                regions_reserve(&map, 0, ARENA_LIMIT - ARENA_BASE, RegionReservation, PROTECT_A,
                                &other) == RegionsNoMemory);
    host_expect("reserve nothing", regions_reserve(&map, 0, 0, RegionReservation, PROTECT_A,
                                                   &other) == RegionsNoMemory);

    host_expect("commit unreserved memory",
                regions_commit(&map, 0x01000000, 0x1000, PROTECT_A, record, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("commit running off the end of a reservation",
                regions_commit(&map, base + 60 * KIB, 8 * KIB, PROTECT_A, record, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("nothing reported for a refused commit", recorded.len == 0);
    host_expect("decommit unreserved memory",
                regions_decommit(&map, 0x01000000, 0x1000, record_released, &recorded) ==
                    RegionsInvalidAddress);

    host_expect("release inside a reservation",
                regions_release(&map, base + REGIONS_PAGE_SIZE, record_released, &recorded) ==
                    RegionsInvalidAddress);
    host_expect("release unreserved memory", regions_release(&map, 0x01000000, record_released,
                                                             &recorded) == RegionsInvalidAddress);
    host_expect("refused release keeps the reservation", regions_lookup(&map, base) != NULL);
}

/* A table its room cannot grow past 64 regions refuses the next, and changes nothing. */
#define LIMITED_REGIONS 64

static void test_table_exhaustion(void)
{
    RegionMap map;
    Room limited = {LIMITED_REGIONS * sizeof(Region), 0};
    regions_init(&map, ARENA_BASE, ARENA_LIMIT, host_room, &limited);

    uint32_t first = reserve(&map, 0, 1);
    uint32_t base = 0;
    Recorded recorded = {0};
    for (int i = 1; i < LIMITED_REGIONS; i++) {
        reserve(&map, 0, 1);
    }

    host_expect("full table refuses", regions_reserve(&map, 0, 1, RegionReservation, PROTECT_A,
                                                      &base) == RegionsNoMemory);
    host_expect("live region untouched", regions_lookup(&map, first) != NULL);

    host_expect("release frees a slot",
                regions_release(&map, first, record_released, &recorded) == RegionsOk);
    host_expect("slot reusable",
                regions_reserve(&map, 0, 1, RegionReservation, PROTECT_A, &base) == RegionsOk);
}

/*
 * Every other page committed makes one run each, until there is no room left
 * for a commit's worst case in runs the room cannot grow past 128; a refused
 * commit reports nothing and changes nothing.
 */
#define LIMITED_RUNS 128

static void test_runs_exhaustion(void)
{
    RegionMap map;
    Recorded recorded = {0};
    Room limited = {LIMITED_RUNS * sizeof(RegionRun), 0};
    regions_init(&map, ARENA_BASE, ARENA_LIMIT, host_room, &limited);

    uint32_t base = reserve(&map, 0, 2 * LIMITED_RUNS * REGIONS_PAGE_SIZE);
    uint32_t page = 0;

    while (regions_commit(&map, base + 2 * page * REGIONS_PAGE_SIZE, 1, PROTECT_A, record,
                          &recorded) == RegionsOk) {
        page++;
    }

    host_expect_u32("room kept for a split and a run", page, LIMITED_RUNS - 1);

    recorded.len = 0;
    host_expect("refused again", regions_commit(&map, base + 2 * page * REGIONS_PAGE_SIZE, 1,
                                                PROTECT_A, record, &recorded) == RegionsNoMemory);
    host_expect("the refused commit reported nothing", recorded.len == 0);
    host_expect("and committed nothing",
                !regions_is_committed(&map, range_of(base + 2 * page * REGIONS_PAGE_SIZE, 1)));
    host_expect("a decommit that splits nothing still fits",
                regions_decommit(&map, base, 1, record_released, &recorded) == RegionsOk);
}

/*
 * With room to grow, a map holds far more than its tables' first sizes: three
 * hundred regions and two thousand runs, as a program of thirty modules and a
 * busy heap makes; finished, it has given back everything it took.
 */
static void test_tables_grow(void)
{
    RegionMap map;
    Room grown = {0, 0};
    Recorded recorded = {0};
    uint32_t base = 0;
    bool all = true;

    regions_init(&map, ARENA_BASE, ARENA_LIMIT, host_room, &grown);
    for (int i = 0; i < 300 && all; i++) {
        all = regions_reserve(&map, 0, 1, RegionReservation, PROTECT_A, &base) == RegionsOk;
    }
    host_expect("three hundred regions", all && map.regions_capacity >= 300);

    base = reserve(&map, 0, 2000 * REGIONS_PAGE_SIZE);
    for (uint32_t page = 0; page < 2000 && all; page++) {
        recorded.len = 0;
        all = regions_commit(&map, base + page * REGIONS_PAGE_SIZE, 1,
                             page % 2 != 0 ? PROTECT_B : PROTECT_A, record, &recorded) == RegionsOk;
    }
    host_expect("two thousand runs, each page its own", all && map.committed_len == 2000);
    host_expect("the first region kept through the growth",
                regions_lookup(&map, ARENA_BASE) != NULL);

    regions_finish(&map);
    host_expect("finished, everything given back",
                grown.held == 0 && map.regions == NULL && map.committed == NULL);
}

/*
 * An image is a region like any other to the map: placed at its base, avoided
 * by every later reservation, and committed and released by the loader. That
 * the program itself can do neither is KERNEL32's rule (ADR-054).
 */
static void test_images(void)
{
    RegionMap map;
    Recorded recorded = {0};
    with_arena(&map);

    uint32_t image = 0;
    host_expect("image at its base", regions_reserve(&map, ARENA_BASE, 0x6000, RegionImage,
                                                     PROTECT_A, &image) == RegionsOk &&
                                         image == ARENA_BASE);
    host_expect("an image", regions_lookup(&map, image)->kind == RegionImage);
    host_expect_u32("a reservation goes past it", reserve(&map, 0, 1),
                    ARENA_BASE + REGIONS_GRANULARITY);
    host_expect("reserve over the image",
                regions_reserve(&map, image, 1, RegionReservation, PROTECT_A, &image) ==
                    RegionsInvalidAddress);

    host_expect("the loader commits it", regions_commit(&map, ARENA_BASE, 0x6000, PROTECT_A, record,
                                                        &recorded) == RegionsOk);
    recorded.len = 0;
    host_expect("and releases it",
                regions_release(&map, ARENA_BASE, record_released, &recorded) == RegionsOk);
    host_expect("its pages reported", recorded.len == 1 && recorded.ranges[0].size == 0x6000);
    host_expect("no longer a region", regions_lookup(&map, ARENA_BASE) == NULL);
}

static void test_protect(void)
{
    RegionMap map;
    Recorded recorded = {0};
    uint32_t old = 0;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);
    regions_commit(&map, base, 8 * KIB, PROTECT_A, record, &recorded);

    host_expect("protect the second page",
                regions_protect(&map, base + 0x1000, 0x10, PROTECT_B, &old) == RegionsOk);
    host_expect_u32("the old protection", old, PROTECT_A);
    host_expect("the page changed, its neighbour did not",
                map.committed_len == 2 && map.committed[1].protection == PROTECT_B &&
                    map.committed[1].range.base == base + 0x1000);

    host_expect("both pages, the first one's reported",
                regions_protect(&map, base, 8 * KIB, PROTECT_A, &old) == RegionsOk &&
                    old == PROTECT_A && map.committed_len == 1);

    old = 0x55;
    host_expect("a reserved page cannot be protected",
                regions_protect(&map, base + 0x2000, 0x1000, PROTECT_B, &old) ==
                    RegionsInvalidAddress);
    host_expect("nor a span reaching one",
                regions_protect(&map, base, 12 * KIB, PROTECT_B, &old) == RegionsInvalidAddress);
    host_expect("nor a free page", regions_protect(&map, 0x01000000, 0x1000, PROTECT_B, &old) ==
                                       RegionsInvalidAddress);
    host_expect("nor nothing",
                regions_protect(&map, base, 0, PROTECT_B, &old) == RegionsInvalidAddress);
    host_expect("a refusal changes nothing",
                old == 0x55 && map.committed_len == 1 && map.committed[0].protection == PROTECT_A);
}

static void test_query(void)
{
    RegionMap map;
    Recorded recorded = {0};
    RegionsQuery query;
    with_arena(&map);

    uint32_t base = reserve(&map, 0, 16 * KIB);
    uint32_t other = reserve(&map, 0x00500000, 64 * KIB);
    regions_commit(&map, base, 4 * KIB, PROTECT_A, record, &recorded);
    regions_commit(&map, base + 0x1000, 4 * KIB, PROTECT_B, record, &recorded);

    host_expect("a committed page", regions_query(&map, base + 0x123, &query));
    host_expect("rounded to its page, one page long",
                query.run.base == base && query.run.size == 0x1000 &&
                    query.state == RegionPageCommitted && query.protection == PROTECT_A &&
                    query.region != NULL && query.region->range.base == base);

    regions_query(&map, base + 0x1000, &query);
    host_expect("the next run", query.run.size == 0x1000 && query.protection == PROTECT_B);

    regions_query(&map, base + 0x2000, &query);
    host_expect("reserved to the region's end",
                query.state == RegionPageReserved && query.run.base == base + 0x2000 &&
                    query.run.size == 0x2000 && query.protection == 0);

    regions_query(&map, base + 0x4000, &query);
    host_expect("free up to the next region",
                query.state == RegionPageFree && query.region == NULL &&
                    query.run.base == base + 0x4000 && range_end(query.run) == other);

    regions_query(&map, other + 0x10000, &query);
    host_expect("free up to the arena's end",
                query.state == RegionPageFree && range_end(query.run) == ARENA_LIMIT);

    regions_commit(&map, other + 0x1000, 0x1000, PROTECT_A, record, &recorded);
    regions_query(&map, other, &query);
    host_expect("reserved up to the first run",
                query.state == RegionPageReserved && query.run.size == 0x1000);

    /* Neighbours committed alike share a run; an answer never leaves its region. */
    uint32_t left = reserve(&map, 0x00600000, 64 * KIB);
    uint32_t right = reserve(&map, 0x00610000, 64 * KIB);
    regions_commit(&map, left, 64 * KIB, PROTECT_A, record, &recorded);
    regions_commit(&map, right, 64 * KIB, PROTECT_A, record, &recorded);
    regions_query(&map, left + 0x1000, &query);
    host_expect("clipped at its region's end",
                range_end(query.run) == right && query.region->range.base == left);

    host_expect("below the arena has no answer", !regions_query(&map, 0x1000, &query));
    host_expect("nor above it", !regions_query(&map, ARENA_LIMIT, &query));
}

void test_regions(void)
{
    test_reserve_placement();
    test_lowest_fit_reuses_a_hole();
    test_commit_reports_new_pages_only();
    test_recommit_changes_protection();
    test_decommit();
    test_refused_commit();
    test_release();
    test_release_between_neighbours();
    test_refusals();
    test_table_exhaustion();
    test_runs_exhaustion();
    test_tables_grow();
    test_images();
    test_protect();
    test_query();
}
