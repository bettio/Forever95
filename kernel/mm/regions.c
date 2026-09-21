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

static Region *free_slot(RegionMap *map)
{
    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        if (!map->regions[i].used) {
            return &map->regions[i];
        }
    }

    return NULL;
}

static Region *reservation_containing(RegionMap *map, PhysRange range)
{
    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        Region *region = &map->regions[i];

        if (region->used && region->kind == RegionReservation &&
            range_set_contains(&region->range, 1, range)) {
            return region;
        }
    }

    return NULL;
}

/*
 * A removal only needs a new entry when it cuts a hole strictly inside one,
 * and then that is the only entry it touches. Asking first lets a caller
 * refuse before it has changed anything else.
 */
static bool removal_fits(const RegionMap *map, PhysRange range)
{
    if (map->committed_len < REGIONS_COMMITTED_CAPACITY) {
        return true;
    }

    for (size_t i = 0; i < map->committed_len; i++) {
        PhysRange entry = map->committed[i];

        if (entry.base < range.base && range_end(entry) > range_end(range)) {
            return false;
        }
    }

    return true;
}

static regions_error_t from_phys(phys_error_t error)
{
    switch (error) {
    case PhysOk:
        return RegionsOk;
    case PhysNoMemory:
    case PhysNoMetadataSpace:
        return RegionsNoMemory;
    default:
        return RegionsInvalidAddress;
    }
}

void regions_init(RegionMap *map, PhysAllocator *allocator)
{
    memset(map, 0, sizeof(*map));
    map->allocator = allocator;
}

regions_error_t regions_add_image(RegionMap *map, PhysRange image)
{
    Region *slot = free_slot(map);
    if (slot == NULL) {
        return RegionsNoMemory;
    }

    regions_error_t error = from_phys(phys_reserve_range(map->allocator, image, PhysReserveClaim));
    if (error != RegionsOk) {
        return error;
    }

    slot->range = image;
    slot->kind = RegionImage;
    slot->used = true;

    return RegionsOk;
}

regions_error_t regions_remove_image(RegionMap *map, uint32_t base)
{
    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        Region *region = &map->regions[i];

        if (region->used && region->kind == RegionImage && region->range.base == base) {
            region->used = false;
            return RegionsOk;
        }
    }

    return RegionsInvalidAddress;
}

regions_error_t regions_reserve(RegionMap *map, uint32_t address, uint32_t size, uint32_t *base_out)
{
    Region *slot = free_slot(map);
    if (slot == NULL) {
        return RegionsNoMemory;
    }

    PhysRange range;
    phys_error_t error;

    if (address == 0) {
        uint64_t rounded = round_up(size, REGIONS_PAGE_SIZE);
        if (size == 0 || rounded > 0xFFFFFFFFULL) {
            return RegionsNoMemory;
        }

        error = phys_allocate_aligned_range(map->allocator, (uint32_t) rounded, REGIONS_GRANULARITY,
                                            &range);
    } else {
        uint64_t base = round_down(address, REGIONS_GRANULARITY);
        uint64_t end = round_up((uint64_t) address + size, REGIONS_PAGE_SIZE);
        if (size == 0 || end > 0x100000000ULL) {
            return RegionsInvalidAddress;
        }

        range = range_make(base, end);
        error = phys_reserve_range(map->allocator, range, PhysReserveExclusive);
    }

    if (error != PhysOk) {
        return from_phys(error);
    }

    slot->range = range;
    slot->kind = RegionReservation;
    slot->used = true;
    *base_out = range.base;

    return RegionsOk;
}

regions_error_t regions_commit(RegionMap *map, uint32_t address, uint32_t size,
                               regions_commit_fn on_commit, void *context)
{
    PhysRange span;
    if (!page_span(address, size, &span) || reservation_containing(map, span) == NULL) {
        return RegionsInvalidAddress;
    }

    if (range_set_contains(map->committed, map->committed_len, span)) {
        return RegionsOk;
    }

    if (map->committed_len == REGIONS_COMMITTED_CAPACITY) {
        return RegionsNoMemory;
    }

    /* The gaps are found before inserting, since afterwards there are none. */
    uint64_t cursor = span.base;
    uint64_t end = range_end(span);

    for (size_t i = 0; i < map->committed_len && cursor < end; i++) {
        PhysRange entry = map->committed[i];

        if (range_end(entry) <= cursor) {
            continue;
        }
        if (entry.base >= end) {
            break;
        }
        if (entry.base > cursor && !on_commit(range_make(cursor, entry.base), context)) {
            return RegionsNoMemory;
        }

        cursor = range_end(entry);
    }

    if (cursor < end && !on_commit(range_make(cursor, end), context)) {
        return RegionsNoMemory;
    }

    range_set_insert(map->committed, &map->committed_len, REGIONS_COMMITTED_CAPACITY, span);

    return RegionsOk;
}

static void report_committed(const RegionMap *map, PhysRange span, regions_decommit_fn on_decommit,
                             void *context)
{
    uint64_t end = range_end(span);

    for (size_t i = 0; i < map->committed_len; i++) {
        PhysRange entry = map->committed[i];
        uint64_t from = entry.base > span.base ? entry.base : span.base;
        uint64_t to = range_end(entry) < end ? range_end(entry) : end;

        if (from < to) {
            on_decommit(range_make(from, to), context);
        }
    }
}

regions_error_t regions_decommit(RegionMap *map, uint32_t address, uint32_t size,
                                 regions_decommit_fn on_decommit, void *context)
{
    PhysRange span;
    if (!page_span(address, size, &span) || reservation_containing(map, span) == NULL) {
        return RegionsInvalidAddress;
    }

    /* Checked first, so nothing is reported for a decommit that then fails. */
    if (!removal_fits(map, span)) {
        return RegionsNoMemory;
    }

    report_committed(map, span, on_decommit, context);
    range_set_remove(map->committed, &map->committed_len, REGIONS_COMMITTED_CAPACITY, span);

    return RegionsOk;
}

regions_error_t regions_release(RegionMap *map, uint32_t base, regions_decommit_fn on_decommit,
                                void *context)
{
    Region *region = NULL;

    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        if (map->regions[i].used && map->regions[i].kind == RegionReservation &&
            map->regions[i].range.base == base) {
            region = &map->regions[i];
            break;
        }
    }

    if (region == NULL) {
        return RegionsInvalidAddress;
    }

    /*
     * Everything that can fail is checked before anything changes, so a
     * refused release leaves the reservation exactly as it was.
     */
    if (!removal_fits(map, region->range)) {
        return RegionsNoMemory;
    }

    regions_error_t error = from_phys(phys_release_range(map->allocator, region->range));
    if (error != RegionsOk) {
        return error;
    }

    report_committed(map, region->range, on_decommit, context);
    range_set_remove(map->committed, &map->committed_len, REGIONS_COMMITTED_CAPACITY,
                     region->range);
    region->used = false;

    return RegionsOk;
}

const Region *regions_lookup(const RegionMap *map, uint32_t address)
{
    PhysRange byte = {address, 1};

    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        if (map->regions[i].used && range_set_contains(&map->regions[i].range, 1, byte)) {
            return &map->regions[i];
        }
    }

    return NULL;
}

bool regions_is_committed(const RegionMap *map, PhysRange range)
{
    return range_set_contains(map->committed, map->committed_len, range);
}
