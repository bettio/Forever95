/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _POOL_ROUND_H_
#define _POOL_ROUND_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * One round over the pools that NetBSD's kernel has its memory in. It drains
 * one at a time, the next that has a page, for ever round and round, and does
 * not say when it begins again.
 */
typedef struct
{
    /* Drains the next pool, and says which it was. */
    void *(*drain_next)(void);
    /* Whether the pool kept a page. One that has none is passed over from then on. */
    bool (*has_pages)(void *pool);
    /* Shown each pool as it has been drained; true ends the round. */
    bool (*enough)(void *pool, uint32_t bytes);
} PoolRound;

/* More than there are pools, for a round that would not end otherwise. */
#define POOL_ROUND_MOST 1000U

/**
 * @brief Drain every pool that has a page, or as many as are enough
 *
 * @param bytes What enough() is called with
 */
void pool_round(const PoolRound *round, uint32_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* _POOL_ROUND_H_ */
