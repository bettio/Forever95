/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Pong answers each of ping's notifications with one of its own, every other
 * one deferred: it goes out with pong's next wait, once notified() has
 * returned. Ping only finishes if every answer arrives. Pong's id for the
 * channel is above 31, so its bit comes in a wait's high half.
 */

#include "microkit.h"

#define PING 35

static unsigned int count;

void init(void)
{
}

void notified(microkit_channel ch)
{
    if (ch != PING) {
        return;
    }

    count++;
    if (count % 2 == 0) {
        microkit_deferred_notify(PING);
    } else {
        microkit_notify(PING);
    }
    if (count == 100) {
        microkit_dbg_puts("100 notifications\n");
    }
}
