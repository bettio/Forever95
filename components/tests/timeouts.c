/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that is told when a time has passed (ADR-694), by sDDF's timer
 * client: after 50 ms, never sooner; after no time at all; and after the 20 ms
 * asked for in place of a minute, which is not heard of. Then it says so to
 * its keeper, whose wait is all that keeps the run going, and leaves another
 * minute asked for, which nothing waits for.
 */

#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "sddf/timer/client.h"
#include "test_print.h"

/* A channel nobody is at the other end of, for the time, and the keeper's. */
#define TIMER 5U
#define KEEPER 0U

#define NS_PER_MS 1000000U
#define MINUTE_MS 60000U

static uint64_t asked_at;
static uint32_t asked_ms;
static uint32_t heard;

static void ask(uint32_t milliseconds)
{
    asked_ms = milliseconds;
    asked_at = sddf_timer_time_now(TIMER);
    sddf_timer_set_timeout(TIMER, (uint64_t) milliseconds * NS_PER_MS);
}

/* A host hard at work makes a tick late, so only far too late is wrong. */
static void say_heard(void)
{
    uint64_t passed = sddf_timer_time_now(TIMER) - asked_at;
    bool right = passed >= (uint64_t) asked_ms * NS_PER_MS &&
                 passed < (uint64_t) (asked_ms + MINUTE_MS / 2U) * NS_PER_MS;

    microkit_dbg_puts(right ? "in time after " : "at the wrong time after ");
    test_print_number(asked_ms);
    microkit_dbg_puts(" ms\n");
}

void init(void)
{
    ask(50);
}

void notified(microkit_channel ch)
{
    if (ch != TIMER) {
        microkit_dbg_puts("another channel\n");
        return;
    }

    say_heard();
    heard++;
    if (heard == 1) {
        ask(0);
    } else if (heard == 2) {
        ask(MINUTE_MS);
        ask(20);
    } else {
        ask(MINUTE_MS);
        microkit_notify(KEEPER);
    }
}
