/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver whose cable is pulled out and put
 * back (ADR-692): the driver says both, gives back unsent what it is handed
 * in between, and the card works as before afterwards.
 */

#include <stddef.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netkit.h"
#include "netpeer.h"

#define LENGTH 100U
#define ANSWER_MS 5000U
#define CHANGE_MS 5000U

static uint32_t next_number;

static void send_one(void)
{
    uint8_t *buffer = netkit_buffer();

    netpeer_make(buffer, LENGTH, 1, next_number);
    netkit_send(buffer, LENGTH);
}

static void ask_the_peer(void)
{
    uint32_t received;
    const uint8_t *frame;

    send_one();
    frame = netkit_receive(&received, ANSWER_MS);
    if (frame == NULL) {
        microkit_dbg_puts("no answer\n");
        return;
    }
    microkit_dbg_puts(netpeer_came_back(frame, received, LENGTH, 1, next_number, 0)
                          ? "answered\n"
                          : "a wrong answer\n");
    netkit_done(frame);
    next_number++;
}

static bool wait_for_link(uint32_t link)
{
    while (netkit_info->link != link) {
        if (!forever95_wait_channel(NET_RX_CHANNEL, CHANGE_MS)) {
            microkit_dbg_puts("nothing changed\n");
            return false;
        }
    }

    return true;
}

void init(void)
{
    if (!netkit_open()) {
        return;
    }

    ask_the_peer();
    microkit_dbg_puts("waiting for the cable to go\n");
    if (!wait_for_link(0)) {
        return;
    }
    send_one();
    if (!netkit_all_sent()) {
        microkit_dbg_puts("a buffer never came back\n");
    }
    netkit_say("sent without a cable, and given back ", netkit_info->tx_dropped);
    microkit_dbg_puts("waiting for the cable\n");
    if (wait_for_link(1)) {
        ask_the_peer();
    }
}

void notified(microkit_channel ch)
{
    (void) ch;
}
