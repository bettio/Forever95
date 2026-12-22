/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that, once notified, never waits until the one that notified
 * it says so in the page they share: a program hard at work beside the
 * others, which counts how far it gets.
 */

#include <stdint.h>

#include "microkit.h"

/* Written by the start list. */
uintptr_t busy_at;

void init(void)
{
}

void notified(microkit_channel ch)
{
    volatile uint32_t *busy = (volatile uint32_t *) busy_at;

    (void) ch;
    while (busy[0] != 0) {
        busy[1]++;
    }
}
