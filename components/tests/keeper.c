/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What keeps the run going while timeouts.c waits for its own: a timed wait
 * for its word, and a second one for nothing, which the clock says is as long
 * as asked for.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "sddf/timer/client.h"

#define TIMEOUTS 0U
#define AT_MOST_MS 20000U
#define NOTHING_MS 100U
#define NS_PER_MS 1000000U

/* A wait of ADR-572's ends with a tick, and may begin just before one. */
#define TICK_MS 10U

void init(void)
{
    microkit_dbg_puts(forever95_wait_channel(TIMEOUTS, AT_MOST_MS) ? "told\n" : "not told\n");

    uint64_t before = sddf_timer_time_now(0);
    bool notified = forever95_wait_channel(TIMEOUTS, NOTHING_MS);
    uint64_t passed = sddf_timer_time_now(0) - before;

    microkit_dbg_puts(!notified && passed >= (uint64_t) (NOTHING_MS - TICK_MS) * NS_PER_MS &&
                              passed < (uint64_t) AT_MOST_MS * NS_PER_MS
                          ? "the clock goes as the waits do\n"
                          : "the clock is wrong\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
