/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that breaks a rule of the calls of ADR-694 or of the network's
 * offer (ADR-702), a build for each, and is ended for it before it can say
 * anything.
 */

#include <stdint.h>

#include "forever95/component_abi.h"
#include "forever95/memory.h"
#include "forever95/net_server.h"
#include "microkit.h"
#include "sddf/timer/client.h"

#define PEER 0U
#define NOBODY 5U

/* Where the start list maps a region that has a second map, and one of a page. */
#define SHARED_REGION ((NetRegion *) 0x10000000U)
#define SMALL_REGION ((NetRegion *) 0x20000000U)

static void raw_random(uint32_t into, uint32_t size)
{
    uint32_t id = COMPONENT_CALL_RANDOM;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(into), "d"(size) : "memory");
}

void init(void)
{
#if defined(MISUSE_IMAGE)
    /* Its own code is a region of its space, but none it took. */
    forever95_memory_give((void *) COMPONENT_ARENA_BASE);
#elif defined(MISUSE_INSIDE)
    forever95_memory_give((uint8_t *) forever95_memory_take(COMPONENT_ARENA_BASE) + 0x1000U);
#elif defined(MISUSE_CHANNEL)
    sddf_timer_set_timeout(PEER, 0);
#elif defined(MISUSE_RANDOM)
    raw_random(COMPONENT_ARENA_BASE, COMPONENT_RANDOM_MAX + 1U);
#elif defined(MISUSE_OFFER_IMAGE)
    (void) forever95_offer_network((NetRegion *) COMPONENT_ARENA_BASE, NOBODY);
#elif defined(MISUSE_OFFER_SHARED)
    (void) forever95_offer_network(SHARED_REGION, NOBODY);
#elif defined(MISUSE_OFFER_SMALL)
    (void) forever95_offer_network(SMALL_REGION, NOBODY);
#elif defined(MISUSE_OFFER_CHANNEL)
    (void) forever95_offer_network(SMALL_REGION, PEER);
#endif
    microkit_dbg_puts("not ended\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
