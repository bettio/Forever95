/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "entropy.h"

#include <stdbool.h>

#include "cpu_tsc.h"
#include "pit.h"
#include "random_pool.h"

/*
 * The top halves change the noise alone, and those who take bytes, one at a
 * time under the kernel lock, the key alone: a sample folded in while the key
 * reads the noise is in this answer or in the next.
 */
static RandomPool pool;
static bool counts_cycles;

void entropy_init(void)
{
    counts_cycles = cpu_tsc_reported();
}

void entropy_note(uint32_t line)
{
    if (counts_cycles) {
        random_pool_note(&pool, (uint32_t) cpu_tsc_read());
        return;
    }

    /* The timer's own interrupts all come at the same count of its channel. */
    if (line != PIT_IRQ_LINE) {
        uint32_t divisor;

        random_pool_note(&pool, pit_elapsed(&divisor));
    }
}

void entropy_take(uint8_t *out, size_t size)
{
    random_pool_take(&pool, out, size);
}
