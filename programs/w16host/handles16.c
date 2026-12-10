/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The tables of the handles 16-bit code holds: open addressing from each
 * low word's home slot. A table never fills in practice, since a kind's low
 * words are as many as USER32's slots of it; when one does, the home slot
 * takes the newest value.
 */

#include "w16_handles.h"

#define WORD_MASK 0xFFFFU
/* Fibonacci hashing of a word: the low words of one kind step by four. */
#define HASH_MULTIPLIER 40503U
#define HASH_SHIFT 7U

static uint32_t home_of(uint16_t low)
{
    return ((uint32_t) low * HASH_MULTIPLIER >> HASH_SHIFT) % W16_HANDLE_SLOTS;
}

uint16_t w16_handle_cut(W16Handles *handles, w16_handle_t kind, uint32_t full)
{
    uint16_t low = (uint16_t) (full & WORD_MASK);
    uint32_t *table = handles->full[kind];
    uint32_t home = home_of(low);

    if (low == 0) {
        return 0;
    }
    for (uint32_t step = 0; step < W16_HANDLE_SLOTS; step++) {
        uint32_t *slot = &table[(home + step) % W16_HANDLE_SLOTS];

        if (*slot == 0 || (*slot & WORD_MASK) == low) {
            *slot = full;
            return low;
        }
    }
    table[home] = full;

    return low;
}

bool w16_handle_find(const W16Handles *handles, w16_handle_t kind, uint16_t low, uint32_t *full_out)
{
    const uint32_t *table = handles->full[kind];
    uint32_t home = home_of(low);

    for (uint32_t step = 0; step < W16_HANDLE_SLOTS && low != 0; step++) {
        uint32_t slot = table[(home + step) % W16_HANDLE_SLOTS];

        if (slot == 0) {
            return false;
        }
        if ((slot & WORD_MASK) == low) {
            *full_out = slot;
            return true;
        }
    }

    return false;
}
