/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver that is sent far more than it has
 * buffers for and gives none back for a while (ADR-692). The frames wait, in
 * the card's ring and behind it, and once buffers come back all of them do,
 * in the order they were sent.
 */

#include <stddef.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netkit.h"
#include "netpeer.h"

#define COPIES 200U
#define ANSWER_MS 5000U
/* Long enough for the ring to fill, once the buffers have. */
#define HOLD_MS 300U
#define TRIES 500U
#define TRY_MS 10U

/* Whether every buffer filled up and the driver went on without one. */
static bool driver_waits(void)
{
    for (uint32_t i = 0; i < TRIES; i++) {
        if (netkit_info->rx_waits != 0) {
            return true;
        }
        (void) forever95_wait_channel(NET_TX_CHANNEL, TRY_MS);
    }

    return false;
}

void init(void)
{
    uint32_t back = 0;
    uint32_t wrong = 0;

    if (!netkit_open()) {
        return;
    }

    uint8_t *buffer = netkit_buffer();

    netpeer_make(buffer, NET_FRAME_MAX, COPIES, 0);
    netkit_send(buffer, NET_FRAME_MAX);
    if (!driver_waits()) {
        microkit_dbg_puts("the driver never went without a buffer\n");
    }
    (void) forever95_wait_channel(NET_TX_CHANNEL, HOLD_MS);
    netkit_say("frames taken with every buffer held ", netkit_info->rx_frames);

    while (back < COPIES) {
        uint32_t received;
        const uint8_t *frame = netkit_receive(&received, ANSWER_MS);

        if (frame == NULL) {
            break;
        }
        if (!netpeer_came_back(frame, received, NET_FRAME_MAX, COPIES, 0, back)) {
            wrong++;
        }
        netkit_done(frame);
        back++;
    }
    netkit_say("frames in all ", back);
    netkit_say("out of order or damaged ", wrong);
    netkit_say("card resets ", netkit_info->restarts);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
