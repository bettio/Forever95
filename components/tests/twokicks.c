/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * It notifies the NE2000's component, which ends for it with its card's
 * interrupt raised, and once that has ended the RTL8139's, whose own
 * interrupt has to come all the same (ADR-690).
 */

#include "forever95/wait_channel.h"
#include "microkit.h"

#define NE2000 0U
#define RTL8139 1U
/* Three times what the NE2000's component stays before it ends. */
#define APART_MS 300U

void init(void)
{
    microkit_notify(NE2000);
    (void) forever95_wait_channel(NE2000, APART_MS);
    microkit_notify(RTL8139);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
