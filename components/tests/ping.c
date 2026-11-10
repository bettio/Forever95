/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Ping, against pong: one notification each way a round, a hundred rounds,
 * then it says so. Before the first, it notifies late, which starts after
 * it, twice on one channel and once on another.
 */

#include "microkit.h"

#define PONG 0
#define LATE_FIRST 1
#define LATE_SECOND 2
#define ROUNDS 100

static unsigned int rounds;

void init(void)
{
    microkit_notify(LATE_FIRST);
    microkit_notify(LATE_FIRST);
    microkit_notify(LATE_SECOND);
    microkit_notify(PONG);
}

void notified(microkit_channel ch)
{
    if (ch != PONG) {
        microkit_dbg_puts("notified on a channel nobody notifies\n");
        return;
    }

    rounds++;
    if (rounds < ROUNDS) {
        microkit_notify(PONG);
        return;
    }
    microkit_dbg_puts("100 rounds\n");
}
