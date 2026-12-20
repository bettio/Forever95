/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "regions.h"

#include "libk.h"

static uint64_t round_up(uint64_t value, uint32_t alignment)
{
    return (value + alignment - 1) & ~((uint64_t) alignment - 1);
}

static uint64_t round_down(uint64_t value, uint32_t alignment)
{
    return value & ~((uint64_t) alignment - 1);
}

/* Widened before rounding, so a range ending at 2^32 cannot wrap to zero. */
static bool page_span(uint32_t address, uint32_t size, PhysRange *out)
{
    uint64_t base = round_down(address, REGIONS_PAGE_SIZE);
    uint64_t end = round_up((uint64_t) address + size, REGIONS_PAGE_SIZE);

    if (size == 0 || end > 0x100000000ULL) {
        return false;
    }

    *out = range_make(base, end);

    return true;
}

static bool overlaps(PhysRange a, PhysRange b)
{
    return a.base < range_end(b) && b.base < range_end(a);
}

/* A table's first size, in entries; each growth doubles it. */
#define TABLE_FIRST_ENTRIES 16U

/*
 * A table grown through the map's room to hold at least @p needed entries,
 * twice as large at a time; false, the table as it was, when there is no room.
 */
static bool grow_table(RegionMap *map, void **table, size_t *capacity, size_t entry, size_t needed)
{
    size_t entries = *capacity != 0 ? *capacity * 2U : TABLE_FIRST_ENTRIES;
    size_t size = 0;

    while (entries < needed) {
        entries *= 2U;
    }
    if (map->room == NULL || entries > SIZE_MAX / entry) {
        return false;
    }

    void *grown = map->room(*table, *capacity * entry, entries * entry, &size, map->room_context);

    if (grown == NULL) {
        return false;
    }
    *table = grown;
    *capacity = size / entry;

    return true;
}

static Region *free_slot(RegionMap *map)
{
    for (size_t i = 0; i < map->regions_capacity; i++) {
        if (!map->regions[i].used) {
            return &map->regions[i];
        }
    }

    size_t first_new = map->regions_capacity;
    void *table = map->regions;

    if (!grow_table(map, &table, &map->regions_capacity, sizeof(Region), first_new + 1U)) {
        return NULL;
    }
    map->regions = table;

    return &map->regions[first_new];
}

static const Region *region_overlapping(const RegionMap *map, PhysRange range)
{
    for (size_t i = 0; i < map->regions_capacity; i++) {
        const Region *region = &map->regions[i];

        if (region->used && overlaps(region->range, range)) {
            return region;
        }
    }

    return NULL;
}

static const Region *region_containing(const RegionMap *map, PhysRange range)
{
    for (size_t i = 0; i < map->regions_capacity; i++) {
        const Region *region = &map->regions[i];

        if (region->used && range_set_contains(&region->range, 1, range)) {
            return region;
        }
    }

    return NULL;
}

/*
 * Lowest fit: every region the candidate collides with pushes it past that
 * region's end, so the loop only ever moves forward and stops at the first
 * boundary that is clear.
 */
static bool lowest_fit(const RegionMap *map, uint32_t size, PhysRange *out)
{
    uint64_t candidate = round_up(map->arena_base, REGIONS_GRANULARITY);

    while (candidate + size <= map->arena_limit) {
        const Region *blocking = region_overlapping(map, range_make(candidate, candidate + size));

        if (blocking == NULL) {
            *out = range_make(candidate, candidate + size);
            return true;
        }

        candidate = round_up(range_end(blocking->range), REGIONS_GRANULARITY);
    }

    return false;
}

static void insert_run_at(RegionMap *map, size_t index, RegionRun run)
{
    memmove(&map->committed[index + 1], &map->committed[index],
            (map->committed_len - index) * sizeof(map->committed[0]));
    map->committed[index] = run;
    map->committed_len++;
}

static void delete_run_at(RegionMap *map, size_t index)
{
    memmove(&map->committed[index], &map->committed[index + 1],
            (map->committed_len - index - 1) * sizeof(map->committed[0]));
    map->committed_len--;
}

/*
 * A span cut out of the runs needs a new entry only when it falls strictly
 * inside one, and setting a span needs one more for its own run. Asking first,
 * with the worst case, lets a caller refuse before it has changed anything:
 * the table grows here, or the caller refuses.
 */
static bool runs_have_room(RegionMap *map, size_t extra)
{
    if (map->committed_len + extra <= map->committed_capacity) {
        return true;
    }

    void *table = map->committed;

    if (!grow_table(map, &table, &map->committed_capacity, sizeof(RegionRun),
                    map->committed_len + extra)) {
        return false;
    }
    map->committed = table;

    return true;
}

static void remove_runs(RegionMap *map, PhysRange span)
{
    uint64_t start = span.base;
    uint64_t end = range_end(span);
    size_t i = 0;

    while (i < map->committed_len) {
        RegionRun *run = &map->committed[i];
        uint64_t run_start = run->range.base;
        uint64_t run_end = range_end(run->range);

        if (run_end <= start || run_start >= end) {
            i++;
            continue;
        }

        if (run_start < start && run_end > end) {
            RegionRun tail = {range_make(end, run_end), run->protection};

            run->range = range_make(run_start, start);
            insert_run_at(map, i + 1, tail);
            return;
        }

        if (run_start < start) {
            run->range = range_make(run_start, start);
            i++;
        } else if (run_end > end) {
            run->range = range_make(end, run_end);
            i++;
        } else {
            delete_run_at(map, i);
        }
    }
}

static bool can_merge(const RegionRun *before, const RegionRun *after)
{
    return range_end(before->range) == after->range.base && before->protection == after->protection;
}

/* The span must hold no run already; neighbours of the same protection merge. */
static void insert_run(RegionMap *map, PhysRange span, uint32_t protection)
{
    size_t index = 0;

    while (index < map->committed_len && map->committed[index].range.base < span.base) {
        index++;
    }

    RegionRun run = {span, protection};
    insert_run_at(map, index, run);

    if (index + 1 < map->committed_len &&
        can_merge(&map->committed[index], &map->committed[index + 1])) {
        map->committed[index].range.size += map->committed[index + 1].range.size;
        delete_run_at(map, index + 1);
    }

    if (index > 0 && can_merge(&map->committed[index - 1], &map->committed[index])) {
        map->committed[index - 1].range.size += map->committed[index].range.size;
        delete_run_at(map, index);
    }
}

static void report_committed(const RegionMap *map, PhysRange span, regions_decommit_fn on_decommit,
                             void *context)
{
    uint64_t end = range_end(span);

    for (size_t i = 0; i < map->committed_len; i++) {
        PhysRange run = map->committed[i].range;
        uint64_t from = run.base > span.base ? run.base : span.base;
        uint64_t to = range_end(run) < end ? range_end(run) : end;

        if (from < to) {
            on_decommit(range_make(from, to), context);
        }
    }
}

void regions_init(RegionMap *map, uint32_t arena_base, uint32_t arena_limit, regions_room_fn room,
                  void *room_context)
{
    memset(map, 0, sizeof(*map));
    map->arena_base = arena_base;
    map->arena_limit = arena_limit;
    map->room = room;
    map->room_context = room_context;
}

void regions_finish(RegionMap *map)
{
    size_t size = 0;

    if (map->room != NULL && map->regions != NULL) {
        (void) map->room(map->regions, map->regions_capacity * sizeof(Region), 0, &size,
                         map->room_context);
    }
    if (map->room != NULL && map->committed != NULL) {
        (void) map->room(map->committed, map->committed_capacity * sizeof(RegionRun), 0, &size,
                         map->room_context);
    }
    map->regions = NULL;
    map->regions_capacity = 0;
    map->committed = NULL;
    map->committed_capacity = 0;
    map->committed_len = 0;
}

regions_error_t regions_reserve(RegionMap *map, uint32_t address, uint32_t size, region_kind_t kind,
                                uint32_t protection, uint32_t *base_out)
{
    Region *slot = free_slot(map);
    if (slot == NULL) {
        return RegionsNoMemory;
    }

    PhysRange range;

    if (address == 0) {
        uint64_t rounded = round_up(size, REGIONS_PAGE_SIZE);
        if (size == 0 || rounded > 0xFFFFFFFFULL || !lowest_fit(map, (uint32_t) rounded, &range)) {
            return RegionsNoMemory;
        }
    } else {
        uint64_t base = round_down(address, REGIONS_GRANULARITY);
        uint64_t end = round_up((uint64_t) address + size, REGIONS_PAGE_SIZE);
        if (size == 0 || base < map->arena_base || end > map->arena_limit) {
            return RegionsInvalidAddress;
        }

        range = range_make(base, end);
        if (region_overlapping(map, range) != NULL) {
            return RegionsInvalidAddress;
        }
    }

    slot->range = range;
    slot->kind = kind;
    slot->protection = protection;
    slot->used = true;
    *base_out = range.base;

    return RegionsOk;
}

regions_error_t regions_commit(RegionMap *map, uint32_t address, uint32_t size, uint32_t protection,
                               regions_commit_fn on_commit, void *context)
{
    PhysRange span;
    if (!page_span(address, size, &span) || region_containing(map, span) == NULL) {
        return RegionsInvalidAddress;
    }

    if (!runs_have_room(map, 2)) {
        return RegionsNoMemory;
    }

    /* The gaps are found before the span is set, since afterwards there are none. */
    uint64_t cursor = span.base;
    uint64_t end = range_end(span);

    for (size_t i = 0; i < map->committed_len && cursor < end; i++) {
        PhysRange run = map->committed[i].range;

        if (range_end(run) <= cursor) {
            continue;
        }
        if (run.base >= end) {
            break;
        }
        if (run.base > cursor && !on_commit(range_make(cursor, run.base), protection, context)) {
            return RegionsNoMemory;
        }

        cursor = range_end(run);
    }

    if (cursor < end && !on_commit(range_make(cursor, end), protection, context)) {
        return RegionsNoMemory;
    }

    remove_runs(map, span);
    insert_run(map, span, protection);

    return RegionsOk;
}

regions_error_t regions_decommit(RegionMap *map, uint32_t address, uint32_t size,
                                 regions_decommit_fn on_decommit, void *context)
{
    PhysRange span;
    if (!page_span(address, size, &span) || region_containing(map, span) == NULL) {
        return RegionsInvalidAddress;
    }

    /* Checked first, so nothing is reported for a decommit that then fails. */
    if (!runs_have_room(map, 1)) {
        return RegionsNoMemory;
    }

    report_committed(map, span, on_decommit, context);
    remove_runs(map, span);

    return RegionsOk;
}

regions_error_t regions_release(RegionMap *map, uint32_t base, regions_decommit_fn on_decommit,
                                void *context)
{
    Region *region = NULL;

    for (size_t i = 0; i < map->regions_capacity; i++) {
        if (map->regions[i].used && map->regions[i].range.base == base) {
            region = &map->regions[i];
            break;
        }
    }

    if (region == NULL) {
        return RegionsInvalidAddress;
    }

    /*
     * Runs merge across the edge between two regions, so cutting one out of
     * the middle can split a run like any decommit can.
     */
    if (!runs_have_room(map, 1)) {
        return RegionsNoMemory;
    }

    report_committed(map, region->range, on_decommit, context);
    remove_runs(map, region->range);
    region->used = false;

    return RegionsOk;
}

regions_error_t regions_protect(RegionMap *map, uint32_t address, uint32_t size,
                                uint32_t protection, uint32_t *old_out)
{
    PhysRange span;
    if (!page_span(address, size, &span) || region_containing(map, span) == NULL ||
        !regions_is_committed(map, span)) {
        return RegionsInvalidAddress;
    }

    if (!runs_have_room(map, 2)) {
        return RegionsNoMemory;
    }

    for (size_t i = 0; i < map->committed_len; i++) {
        if (range_set_contains(&map->committed[i].range, 1, range_make(span.base, span.base + 1))) {
            *old_out = map->committed[i].protection;
            break;
        }
    }

    remove_runs(map, span);
    insert_run(map, span, protection);

    return RegionsOk;
}

/* The first address at or above from where something else begins. */
static uint64_t next_region_base(const RegionMap *map, uint64_t from)
{
    uint64_t next = map->arena_limit;

    for (size_t i = 0; i < map->regions_capacity; i++) {
        const Region *region = &map->regions[i];

        if (region->used && region->range.base >= from && region->range.base < next) {
            next = region->range.base;
        }
    }

    return next;
}

bool regions_query(const RegionMap *map, uint32_t address, RegionsQuery *out)
{
    if (address < map->arena_base || address >= map->arena_limit) {
        return false;
    }

    uint64_t page = round_down(address, REGIONS_PAGE_SIZE);
    const Region *region = regions_lookup(map, (uint32_t) page);

    out->region = region;
    out->protection = 0;

    if (region == NULL) {
        out->state = RegionPageFree;
        out->run = range_make(page, next_region_base(map, page));
        return true;
    }

    uint64_t end = range_end(region->range);

    out->state = RegionPageReserved;

    for (size_t i = 0; i < map->committed_len; i++) {
        const RegionRun *run = &map->committed[i];

        if (run->range.base > page) {
            end = run->range.base < end ? run->range.base : end;
            break;
        }

        if (range_end(run->range) > page) {
            out->state = RegionPageCommitted;
            out->protection = run->protection;
            end = range_end(run->range) < end ? range_end(run->range) : end;
            break;
        }
    }

    out->run = range_make(page, end);

    return true;
}

const Region *regions_lookup(const RegionMap *map, uint32_t address)
{
    PhysRange byte = {address, 1};

    return region_containing(map, byte);
}

bool regions_is_committed(const RegionMap *map, PhysRange range)
{
    uint64_t cursor = range.base;
    uint64_t end = range_end(range);

    for (size_t i = 0; i < map->committed_len && cursor < end; i++) {
        PhysRange run = map->committed[i].range;

        if (run.base > cursor) {
            break;
        }
        if (range_end(run) > cursor) {
            cursor = range_end(run);
        }
    }

    return cursor >= end;
}
