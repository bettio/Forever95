/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "phys.h"

#include "libk.h"

/*
 * Ends are computed in 64 bits throughout. A range stored as base and size is
 * always inside 32 bits, but a caller may still ask about one that is not,
 * and that question has to be answerable without wrapping.
 */
static uint64_t range_end(PhysRange range)
{
    return (uint64_t) range.base + range.size;
}

static bool range_is_representable(PhysRange range)
{
    return range.size != 0 && range_end(range) <= 0x100000000ULL;
}

static bool is_power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

static PhysRange range_make(uint64_t base, uint64_t end)
{
    PhysRange range;
    range.base = (uint32_t) base;
    range.size = (uint32_t) (end - base);

    return range;
}

static void set_sort(PhysRange set[], size_t len)
{
    for (size_t i = 1; i < len; i++) {
        PhysRange key = set[i];
        size_t j = i;

        while (j > 0 && set[j - 1].base > key.base) {
            set[j] = set[j - 1];
            j--;
        }

        set[j] = key;
    }
}

/*
 * Adjacent entries are merged as well as overlapping ones, so a range that
 * exactly abuts its neighbour does not leave a seam the allocator would then
 * be unable to allocate across.
 */
static void set_coalesce(PhysRange set[], size_t *len)
{
    if (*len < 2) {
        return;
    }

    set_sort(set, *len);

    size_t out = 0;
    for (size_t i = 1; i < *len; i++) {
        if (set[i].base <= range_end(set[out])) {
            uint64_t end = range_end(set[out]);
            if (range_end(set[i]) > end) {
                end = range_end(set[i]);
            }
            set[out] = range_make(set[out].base, end);
        } else {
            out++;
            set[out] = set[i];
        }
    }

    *len = out + 1;
}

static phys_error_t set_insert(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
{
    if (*len == capacity) {
        return PhysNoMetadataSpace;
    }

    set[*len] = range;
    (*len)++;
    set_coalesce(set, len);

    return PhysOk;
}

/*
 * Removing the middle of an entry turns it into two, which is the only place
 * the set can grow, and therefore the only place it can run out of room.
 */
static phys_error_t set_remove(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
{
    uint64_t cut_base = range.base;
    uint64_t cut_end = range_end(range);

    for (size_t i = 0; i < *len; i++) {
        uint64_t base = set[i].base;
        uint64_t end = range_end(set[i]);

        if (cut_end <= base || cut_base >= end) {
            continue;
        }

        bool keep_low = cut_base > base;
        bool keep_high = cut_end < end;

        if (keep_low && keep_high) {
            if (*len == capacity) {
                return PhysNoMetadataSpace;
            }

            set[i] = range_make(base, cut_base);
            set[*len] = range_make(cut_end, end);
            (*len)++;
            set_sort(set, *len);
            return PhysOk;
        }

        if (keep_low) {
            set[i] = range_make(base, cut_base);
        } else if (keep_high) {
            set[i] = range_make(cut_end, end);
        } else {
            for (size_t j = i; j + 1 < *len; j++) {
                set[j] = set[j + 1];
            }
            (*len)--;
            i--;
        }
    }

    return PhysOk;
}

static bool set_contains(const PhysRange set[], size_t len, PhysRange range)
{
    uint64_t base = range.base;
    uint64_t end = range_end(range);

    for (size_t i = 0; i < len; i++) {
        if (base >= set[i].base && end <= range_end(set[i])) {
            return true;
        }
    }

    return false;
}

static bool set_intersects(const PhysRange set[], size_t len, PhysRange range)
{
    uint64_t base = range.base;
    uint64_t end = range_end(range);

    for (size_t i = 0; i < len; i++) {
        if (base < range_end(set[i]) && set[i].base < end) {
            return true;
        }
    }

    return false;
}

void phys_init(PhysAllocator *allocator)
{
    memset(allocator, 0, sizeof(*allocator));
}

phys_error_t phys_add_usable_range(PhysAllocator *allocator, PhysRange range)
{
    if (!range_is_representable(range)) {
        return PhysNotManaged;
    }

    uint64_t base = range.base;
    uint64_t end = range_end(range);

    if (base < PHYS_MINIMUM_ADDRESS) {
        base = PHYS_MINIMUM_ADDRESS;
    }
    if (end > PHYS_MAXIMUM_ADDRESS) {
        end = PHYS_MAXIMUM_ADDRESS;
    }

    if (base >= end) {
        return PhysNotManaged;
    }

    PhysRange clipped = range_make(base, end);

    phys_error_t error =
        set_insert(allocator->usable, &allocator->usable_len, PHYS_USABLE_CAPACITY, clipped);
    if (error != PhysOk) {
        return error;
    }

    return set_insert(allocator->available, &allocator->available_len, PHYS_AVAILABLE_CAPACITY,
                      clipped);
}

phys_error_t phys_reserve_range(PhysAllocator *allocator, PhysRange range, phys_reserve_mode_t mode)
{
    if (!range_is_representable(range)) {
        return PhysInvalidRange;
    }

    if (!set_intersects(allocator->usable, allocator->usable_len, range)) {
        return PhysNotManaged;
    }

    /*
     * A range that is only partly free is refused whole rather than clipped:
     * the caller asked for all of it, and handing back a subset silently
     * would be worse than saying no.
     */
    if (mode == PhysReserveExclusive &&
        !set_contains(allocator->available, allocator->available_len, range)) {
        return PhysConflict;
    }

    return set_remove(allocator->available, &allocator->available_len, PHYS_AVAILABLE_CAPACITY,
                      range);
}

phys_error_t phys_release_range(PhysAllocator *allocator, PhysRange range)
{
    if (!range_is_representable(range)) {
        return PhysInvalidRange;
    }

    if (!set_intersects(allocator->usable, allocator->usable_len, range)) {
        return PhysNotManaged;
    }

    if (set_contains(allocator->available, allocator->available_len, range)) {
        return PhysNotReserved;
    }

    /*
     * Only the usable part comes back. Releasing a range that ran off the end
     * of RAM must not invent memory that was never in the memory map.
     */
    for (size_t i = 0; i < allocator->usable_len; i++) {
        uint64_t base = range.base;
        uint64_t end = range_end(range);

        if (base < allocator->usable[i].base) {
            base = allocator->usable[i].base;
        }
        if (end > range_end(allocator->usable[i])) {
            end = range_end(allocator->usable[i]);
        }

        if (base >= end) {
            continue;
        }

        phys_error_t error = set_insert(allocator->available, &allocator->available_len,
                                        PHYS_AVAILABLE_CAPACITY, range_make(base, end));
        if (error != PhysOk) {
            return error;
        }
    }

    return PhysOk;
}

bool phys_is_range_available(const PhysAllocator *allocator, PhysRange range)
{
    if (!range_is_representable(range)) {
        return false;
    }

    return set_contains(allocator->available, allocator->available_len, range);
}

bool phys_is_range_usable(const PhysAllocator *allocator, PhysRange range)
{
    if (!range_is_representable(range)) {
        return false;
    }

    return set_contains(allocator->usable, allocator->usable_len, range);
}

phys_error_t phys_allocate_aligned_range(PhysAllocator *allocator, uint32_t size,
                                         uint32_t alignment, PhysRange *out)
{
    if (size == 0 || !is_power_of_two(alignment)) {
        return PhysInvalidRange;
    }

    bool found = false;
    PhysRange best = {0, 0};

    for (size_t i = 0; i < allocator->available_len; i++) {
        uint64_t end = range_end(allocator->available[i]);

        if (end < size) {
            continue;
        }

        uint64_t candidate = (end - size) & ~((uint64_t) alignment - 1);

        if (candidate < allocator->available[i].base) {
            continue;
        }

        if (!found || candidate > best.base) {
            best = range_make(candidate, candidate + size);
            found = true;
        }
    }

    if (!found) {
        return PhysNoMemory;
    }

    phys_error_t error = phys_reserve_range(allocator, best, PhysReserveExclusive);
    if (error != PhysOk) {
        return error;
    }

    *out = best;

    return PhysOk;
}

uint64_t phys_available_bytes(const PhysAllocator *allocator)
{
    uint64_t total = 0;

    for (size_t i = 0; i < allocator->available_len; i++) {
        total += allocator->available[i].size;
    }

    return total;
}

size_t phys_available_count(const PhysAllocator *allocator)
{
    return allocator->available_len;
}
