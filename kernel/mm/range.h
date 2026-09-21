/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RANGE_H_
#define _RANGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/** A byte range, of physical addresses or, in a region map, of virtual ones. */
typedef struct
{
    uint32_t base;
    uint32_t size;
} PhysRange;

/**
 * @brief One past the last byte of a range
 *
 * Computed in 64 bits: a stored range is always inside 32 bits, but a caller
 * may still ask about one that is not, and that question has to be
 * answerable without wrapping.
 */
uint64_t range_end(PhysRange range);

/**
 * @brief The range [base, end), both of which must fit in 32 bits
 */
PhysRange range_make(uint64_t base, uint64_t end);

/**
 * @brief Whether a range is non-empty and ends at or below 2^32
 */
bool range_is_representable(PhysRange range);

/**
 * @brief Add a range to a sorted set, merging it with anything it touches
 *
 * @param set Entries sorted by base, none overlapping or adjacent
 * @param[in,out] len Entries in use
 * @param capacity Entries the array can hold
 * @return false when the set is full, in which case it is unchanged
 */
bool range_set_insert(PhysRange set[], size_t *len, size_t capacity, PhysRange range);

/**
 * @brief Take a range out of a sorted set
 *
 * @return false when removing the middle of an entry would need one more
 *         entry than capacity allows, in which case the set is unchanged
 */
bool range_set_remove(PhysRange set[], size_t *len, size_t capacity, PhysRange range);

/**
 * @brief Whether one entry of the set covers every byte of the range
 */
bool range_set_contains(const PhysRange set[], size_t len, PhysRange range);

/**
 * @brief Whether any byte of the range is in the set
 */
bool range_set_intersects(const PhysRange set[], size_t len, PhysRange range);

#ifdef __cplusplus
}
#endif

#endif /* _RANGE_H_ */
