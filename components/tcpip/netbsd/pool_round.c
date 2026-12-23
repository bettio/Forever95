/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "pool_round.h"

#include <stddef.h>

/*
 * The round is over when it comes back to the first pool that kept a page. The
 * very first may have given its last one back, and would never be met again.
 */
void pool_round(const PoolRound *round, uint32_t bytes)
{
    void *end = NULL;

    for (uint32_t i = 0; i < POOL_ROUND_MOST; i++) {
        void *pool = round->drain_next();

        if (pool == end || round->enough(pool, bytes)) {
            return;
        }
        if (end == NULL && round->has_pages(pool)) {
            end = pool;
        }
    }
}
