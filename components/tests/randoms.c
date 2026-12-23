/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A component that asks for random bytes (ADR-694): two answers differ, and in
 * 8,192 bytes, asked for in one call of the runtime's, each value a byte has
 * comes at least once, and none comes far too often.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/random.h"
#include "microkit.h"

#define MANY 8192U
#define VALUES 256U
/* Each comes 32 times or so. */
#define TOO_OFTEN 80U

static uint8_t many[MANY];

static bool spread(void)
{
    static uint32_t times[VALUES];

    forever95_random(many, MANY);
    for (uint32_t i = 0; i < MANY; i++) {
        times[many[i]]++;
    }
    for (uint32_t value = 0; value < VALUES; value++) {
        if (times[value] == 0 || times[value] > TOO_OFTEN) {
            return false;
        }
    }

    return true;
}

void init(void)
{
    uint8_t first[32];
    uint8_t second[32];

    forever95_random(first, sizeof(first));
    forever95_random(second, sizeof(second));
    microkit_dbg_puts(memcmp(first, second, sizeof(first)) != 0 ? "two that differ\n"
                                                                : "twice the same\n");
    microkit_dbg_puts(spread() ? "every value\n" : "not every value\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
