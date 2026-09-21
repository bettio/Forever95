/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "range.h"

uint64_t range_end(PhysRange range)
{
    return (uint64_t) range.base + range.size;
}

bool range_is_representable(PhysRange range)
{
    return range.size != 0 && range_end(range) <= 0x100000000ULL;
}

PhysRange range_make(uint64_t base, uint64_t end)
{
    PhysRange range;
    range.base = (uint32_t) base;
    range.size = (uint32_t) (end - base);

    return range;
}

static void sort(PhysRange set[], size_t len)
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
static void coalesce(PhysRange set[], size_t *len)
{
    if (*len < 2) {
        return;
    }

    sort(set, *len);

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

bool range_set_insert(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
{
    if (*len == capacity) {
        return false;
    }

    set[*len] = range;
    (*len)++;
    coalesce(set, len);

    return true;
}

/*
 * Removing the middle of an entry turns it into two, which is the only place
 * the set can grow, and therefore the only place it can run out of room.
 */
bool range_set_remove(PhysRange set[], size_t *len, size_t capacity, PhysRange range)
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
                return false;
            }

            set[i] = range_make(base, cut_base);
            set[*len] = range_make(cut_end, end);
            (*len)++;
            sort(set, *len);
            return true;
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

    return true;
}

bool range_set_contains(const PhysRange set[], size_t len, PhysRange range)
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

bool range_set_intersects(const PhysRange set[], size_t len, PhysRange range)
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
