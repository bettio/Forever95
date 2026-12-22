/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver whose peer sends every frame back
 * (ADR-692): each length there is, several under way at once, held byte for
 * byte to what was sent. The first are shorter than Ethernet's least, so
 * what the driver fills them with is seen as it was on the wire.
 */

#include <stddef.h>
#include <stdint.h>

#include "microkit.h"
#include "netkit.h"
#include "netpeer.h"

#define LENGTHS (NET_FRAME_MAX - NETPEER_FRAME_MIN + 1U)
#define FRAMES (2U * LENGTHS)
/* More than the card sends at once, and fewer than there are buffers. */
#define UNDER_WAY 16U
#define ANSWER_MS 5000U

static uint32_t length_of(uint32_t number)
{
    return NETPEER_FRAME_MIN + number % LENGTHS;
}

static bool send_next(uint32_t number)
{
    uint8_t *buffer = netkit_buffer();

    if (buffer == NULL) {
        netkit_say("no buffer for frame ", number);
        return false;
    }
    netpeer_make(buffer, length_of(number), 1, number);
    netkit_send(buffer, length_of(number));

    return true;
}

void init(void)
{
    uint32_t sent = 0;
    uint32_t back = 0;
    uint32_t wrong = 0;

    if (!netkit_open()) {
        return;
    }

    while (back < FRAMES) {
        while (sent < FRAMES && sent - back < UNDER_WAY && send_next(sent)) {
            sent++;
        }

        uint32_t received;
        const uint8_t *frame = netkit_receive(&received, ANSWER_MS);

        if (frame == NULL) {
            netkit_say("no answer to frame ", back);
            break;
        }
        if (!netpeer_came_back(frame, received, length_of(back), 1, back, 0)) {
            wrong++;
        }
        netkit_done(frame);
        back++;
    }
    netkit_say("frames back ", back);
    netkit_say("not as they were sent ", wrong);
    netkit_say("card resets ", netkit_info->restarts);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
