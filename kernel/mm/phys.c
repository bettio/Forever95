/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "phys.h"

#include "libk.h"

static bool is_power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

static phys_error_t set_insert(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
{
    return range_set_insert(set, len, capacity, range) ? PhysOk : PhysNoMetadataSpace;
}

static phys_error_t set_remove(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
{
    return range_set_remove(set, len, capacity, range) ? PhysOk : PhysNoMetadataSpace;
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

    if (!range_set_intersects(allocator->usable, allocator->usable_len, range)) {
        return PhysNotManaged;
    }

    /*
     * A range that is only partly free is refused whole rather than clipped:
     * the caller asked for all of it, and handing back a subset silently
     * would be worse than saying no.
     */
    if (mode == PhysReserveExclusive &&
        !range_set_contains(allocator->available, allocator->available_len, range)) {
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

    if (!range_set_intersects(allocator->usable, allocator->usable_len, range)) {
        return PhysNotManaged;
    }

    if (range_set_contains(allocator->available, allocator->available_len, range)) {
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

    return range_set_contains(allocator->available, allocator->available_len, range);
}

bool phys_is_range_usable(const PhysAllocator *allocator, PhysRange range)
{
    if (!range_is_representable(range)) {
        return false;
    }

    return range_set_contains(allocator->usable, allocator->usable_len, range);
}

phys_error_t phys_allocate_aligned_range(PhysAllocator *allocator, uint32_t size,
                                         uint32_t alignment, PhysRange *out)
{
    return phys_allocate_aligned_range_below(allocator, size, alignment, UINT64_MAX, out);
}

phys_error_t phys_allocate_aligned_range_below(PhysAllocator *allocator, uint32_t size,
                                               uint32_t alignment, uint64_t limit, PhysRange *out)
{
    if (size == 0 || !is_power_of_two(alignment)) {
        return PhysInvalidRange;
    }

    /*
     * Whoever asks for a frame's alignment gets whole frames. The rest of the
     * last one would be free but no use to the next, and an entry of the table
     * for as long as the range is held.
     */
    if (alignment >= PHYS_FRAME_SIZE) {
        if (phys_whole_frames(size) > UINT32_MAX) {
            return PhysNoMemory;
        }
        size = (uint32_t) phys_whole_frames(size);
    }

    bool found = false;
    PhysRange best = {0, 0};

    for (size_t i = 0; i < allocator->available_len; i++) {
        uint64_t end = range_end(allocator->available[i]);

        if (end > limit) {
            end = limit;
        }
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

uint64_t phys_usable_bytes(const PhysAllocator *allocator)
{
    uint64_t total = 0;

    for (size_t i = 0; i < allocator->usable_len; i++) {
        total += allocator->usable[i].size;
    }

    return total;
}

size_t phys_free_frames(const PhysAllocator *allocator)
{
    size_t frames = 0;

    for (size_t i = 0; i < allocator->available_len; i++) {
        uint64_t base = allocator->available[i].base;
        uint64_t first = (base + PHYS_FRAME_SIZE - 1) / PHYS_FRAME_SIZE;
        uint64_t end = (base + allocator->available[i].size) / PHYS_FRAME_SIZE;

        if (end > first) {
            frames += (size_t) (end - first);
        }
    }

    return frames;
}

size_t phys_available_count(const PhysAllocator *allocator)
{
    return allocator->available_len;
}
