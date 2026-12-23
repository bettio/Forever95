/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that asks to be told of one time and never again, beside another
 * whose times come before and after its own (timeouts.c, ADR-694): it is told
 * once.
 */

#include "microkit.h"
#include "sddf/timer/client.h"

/* A channel nobody is at the other end of. */
#define TIMER 7U
#define NS_PER_MS 1000000ULL

void init(void)
{
    sddf_timer_set_timeout(TIMER, 10U * NS_PER_MS);
}

void notified(microkit_channel ch)
{
    static bool told;

    microkit_dbg_puts(ch != TIMER ? "wrong: another channel\n"
                      : told      ? "wrong: told again\n"
                                  : "told\n");
    told = true;
}
