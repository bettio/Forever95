/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Components with nothing to do on this machine (ADR-694), told apart by name:
 * leaver writes into a region and leaves from init(), as a driver without its
 * card does; stayer, started after it, finds there what it wrote; goer
 * leaves once stayer has told it to, long after it was ready.
 */

#include <stdint.h>

#include "forever95/leave.h"
#include "microkit.h"

#define WORD 0x95959595U
#define GOER 0U

uintptr_t shared_at;

void init(void)
{
    volatile uint32_t *shared = (volatile uint32_t *) shared_at;

    if (microkit_name[0] == 'l') {
        *shared = WORD;
        microkit_dbg_puts("nothing to do here\n");
        forever95_leave();
    }
    if (microkit_name[0] == 's') {
        microkit_dbg_puts(*shared == WORD ? "the region is as it was left\n"
                                          : "the region is another's\n");
        microkit_notify(GOER);
    }
}

void notified(microkit_channel ch)
{
    (void) ch;

    microkit_dbg_puts("done here\n");
    forever95_leave();
}
