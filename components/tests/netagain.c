/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver that starts anew in the middle of its
 * work, as one that ended would (ADR-699): every buffer filled and none given
 * back, frames of its own in the card. The rings are emptied for it, and it
 * has all of its buffers again, and only the frames that come from then on.
 */

#include <stddef.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netkit.h"
#include "netpeer.h"

#define COPIES 100U
#define ANSWER_MS 5000U
#define TRIES 500U
#define TRY_MS 10U
#define FRAMES 80U
#define FIRST_AGAIN 1000U

static void leave_all_full(void)
{
    uint8_t *buffer = netkit_buffer();

    netpeer_make(buffer, NET_FRAME_MAX, COPIES, 0);
    netkit_send(buffer, NET_FRAME_MAX);
    for (uint32_t i = 0; i < TRIES && netkit_info->rx_waits == 0; i++) {
        (void) forever95_wait_channel(NET_TX_CHANNEL, TRY_MS);
    }
    netkit_say("buffers full ", netkit_info->rx_frames);
    for (uint32_t i = 0; i < 4U; i++) {
        buffer = netkit_buffer();
        netpeer_make(buffer, NET_FRAME_MAX, 0, 1U + i);
        netkit_send(buffer, NET_FRAME_MAX);
    }
}

void init(void)
{
    uint32_t back = 0;
    uint32_t others = 0;

    if (!netkit_open()) {
        return;
    }
    leave_all_full();

    if (!netkit_open()) {
        return;
    }
    netkit_say("buffers to send with ", netkit_all_sent() ? NET_BUFFERS : 0);
    for (uint32_t i = 0; i < FRAMES; i++) {
        uint8_t *buffer = netkit_buffer();
        uint32_t received = 0;
        const uint8_t *frame;

        if (buffer == NULL) {
            break;
        }
        netpeer_make(buffer, NET_FRAME_MAX, 1, FIRST_AGAIN + i);
        netkit_send(buffer, NET_FRAME_MAX);
        /* What the wire still had of the frames asked for before may come first. */
        while ((frame = netkit_receive(&received, ANSWER_MS)) != NULL) {
            bool right = netpeer_came_back(frame, received, NET_FRAME_MAX, 1, FIRST_AGAIN + i, 0);

            netkit_done(frame);
            if (right) {
                back++;
                break;
            }
            others++;
        }
    }
    netkit_say("frames back ", back);
    microkit_dbg_puts(others <= COPIES ? "and none that were not asked for\n"
                                       : "and more than were asked for\n");
    netkit_say("card resets ", netkit_info->restarts);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
