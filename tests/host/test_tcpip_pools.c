/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A round over the network stack's pools (components/tcpip/netbsd/
 * pool_round.c, ADR-697), as NetBSD's kernel hands them out: one at a time, for
 * ever, and only those that have a page. Draining a pool takes its idle pages.
 */

#include "host_test.h"
#include "pool_round.h"

#include <stddef.h>

#define POOLS 5U

typedef struct
{
    uint32_t used;
    uint32_t idle;
    uint32_t drained;
} FakePool;

static FakePool pools[POOLS];
static uint32_t next;
static uint32_t drains;
static uint32_t enough_after;
static uint32_t asked_bytes;
/* The pages in use that vanish with the first drain, which nothing promises not to happen. */
static bool vanishing;

static void *drain_next(void)
{
    while (pools[next % POOLS].used + pools[next % POOLS].idle == 0) {
        next++;
    }

    FakePool *pool = &pools[next++ % POOLS];

    pool->idle = 0;
    pool->drained++;
    drains++;
    if (vanishing && drains == 2U) {
        pools[0].used = 0;
    }

    return pool;
}

static bool has_pages(void *pool)
{
    return ((FakePool *) pool)->used + ((FakePool *) pool)->idle != 0;
}

static bool enough(void *pool, uint32_t bytes)
{
    (void) pool;
    asked_bytes = bytes;

    return drains == enough_after;
}

/* How many times a pool was drained in a round that begins at one of them. */
static uint32_t round_from(uint32_t first, const FakePool of[POOLS])
{
    static const PoolRound round = {drain_next, has_pages, enough};

    for (uint32_t i = 0; i < POOLS; i++) {
        pools[i] = of[i];
    }
    next = first;
    drains = 0;
    pool_round(&round, 77);

    return drains;
}

static bool each_with_pages_was_drained(const FakePool of[POOLS])
{
    for (uint32_t i = 0; i < POOLS; i++) {
        if ((of[i].used + of[i].idle != 0) != (pools[i].drained != 0)) {
            return false;
        }
    }

    return true;
}

void test_tcpip_pools(void)
{
    static const FakePool in_use[POOLS] = {{1, 0, 0}, {2, 1, 0}, {1, 0, 0}, {3, 0, 0}, {1, 2, 0}};
    static const FakePool some_idle[POOLS] = {
        {0, 1, 0}, {0, 2, 0}, {1, 0, 0}, {0, 0, 0}, {0, 3, 0}};

    enough_after = 0;
    for (uint32_t first = 0; first < POOLS; first++) {
        host_expect_u32("a round is once round, and to where it began", round_from(first, in_use),
                        POOLS + 1U);
        host_expect("every pool", each_with_pages_was_drained(in_use));
    }
    for (uint32_t first = 0; first < POOLS; first++) {
        host_expect("a round ends though it began at a pool that is no more",
                    round_from(first, some_idle) <= 2U * POOLS);
        host_expect("and has drained each that had a page", each_with_pages_was_drained(some_idle));
    }

    enough_after = 3;
    host_expect_u32("or when it is enough", round_from(0, in_use), 3);
    host_expect_u32("for so many bytes", asked_bytes, 77);

    enough_after = 0;
    vanishing = true;
    host_expect_u32("and in any case", round_from(0, in_use), POOL_ROUND_MOST);
    vanishing = false;
}
