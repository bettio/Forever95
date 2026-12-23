/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * It keeps the order in which two cards on one line are tried (ADR-690). It is
 * ready once the RTL8139's component says that its card is quiet, and the
 * NE2000's is not started before. That one says when it has dealt with its
 * first interrupt, and is kicked to raise another and end with it; when it says
 * that it is raised, the RTL8139's is asked for one more, which has to come once
 * the other has ended.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"

#define NE2000 0U
#define RTL8139 1U
#define PATIENCE_MS 2000U

static bool kicked;

void init(void)
{
    if (!forever95_wait_channel(RTL8139, PATIENCE_MS)) {
        microkit_dbg_puts("the RTL8139 is never quiet\n");
    }
}

void notified(microkit_channel ch)
{
    if (ch == NE2000) {
        microkit_notify(kicked ? RTL8139 : NE2000);
        kicked = true;
    }
}
