/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver with no network behind the card
 * (ADR-692): what can be held of sending alone. A frame too short is filled
 * with zeros up to Ethernet's least, and not a byte further; the longest
 * goes; one the card cannot send comes back unsent; and many more than the
 * card takes at once, or than there are buffers, all go.
 */

#include <stddef.h>
#include <stdint.h>

#include "microkit.h"
#include "netkit.h"

#define FILL 0xA5U
#define MANY 200U

static void fill(uint8_t *buffer)
{
    for (uint32_t i = 0; i < NET_BUFFER_SIZE; i++) {
        buffer[i] = FILL;
    }
}

static void send_one(uint32_t length, uint32_t skew)
{
    uint8_t *buffer = netkit_buffer();

    if (buffer == NULL) {
        microkit_dbg_puts("no buffer came back\n");
        return;
    }
    fill(buffer);
    netkit_send_at(buffer, length, skew);
}

/* How far from @p from on the buffer holds @p value. */
static uint32_t run_of(const uint8_t *buffer, uint32_t from, uint8_t value)
{
    while (from < NET_BUFFER_SIZE && buffer[from] == value) {
        from++;
    }

    return from;
}

/* The shortest frame there is, and what the driver made of its buffer. */
static void send_short(void)
{
    uint8_t *buffer = netkit_buffer();

    if (buffer == NULL) {
        return;
    }
    fill(buffer);
    netkit_send(buffer, NET_FRAME_HEADER);
    (void) netkit_all_sent();

    uint32_t zeros = run_of(buffer, 0, FILL);
    uint32_t rest = run_of(buffer, zeros, 0);

    netkit_say("a frame of 14 bytes, zeros from ", zeros);
    netkit_say("a frame of 14 bytes, zeros up to ", rest);
    if (run_of(buffer, rest, FILL) != NET_BUFFER_SIZE) {
        microkit_dbg_puts("and more of the buffer changed\n");
    }
}

static void say_counts(void)
{
    netkit_say("sent ", netkit_info->tx_frames);
    netkit_say("refused ", netkit_info->tx_dropped);
}

void init(void)
{
    if (!netkit_open()) {
        return;
    }

    send_short();
    send_one(NET_FRAME_MIN, 0);
    send_one(NET_FRAME_MAX, 0);
    (void) netkit_all_sent();
    say_counts();

    send_one(NET_FRAME_HEADER - 1U, 0);
    send_one(NET_FRAME_MAX + 1U, 0);
    send_one(NET_FRAME_MIN, 2);
    send_one(NET_FRAME_MIN, NET_DATA_SIZE);
    if (!netkit_all_sent()) {
        microkit_dbg_puts("refused frames did not come back\n");
    }
    say_counts();

    for (uint32_t i = 0; i < MANY; i++) {
        send_one(NET_FRAME_MIN + i, 0);
    }
    if (!netkit_all_sent()) {
        microkit_dbg_puts("frames did not come back\n");
    }
    say_counts();
    netkit_say("errors ", netkit_info->tx_errors);
    netkit_say("card resets ", netkit_info->restarts);
}

void notified(microkit_channel ch)
{
    (void) ch;
}
