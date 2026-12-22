/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "netpeer.h"

#include "forever95/net_info.h"
#include "netkit.h"

/* IEEE 802's for local experiments. */
#define ETHERTYPE 0x88B5U
#define AT_ETHERTYPE 12U
#define AT_COPIES 14U
#define AT_COPY 16U
#define AT_NUMBER 20U

/* An address of its own making, as its second bit says. */
static const uint8_t peer_address[NET_ADDRESS_SIZE] = {0x02, 0, 0, 0, 0, 0x02};

static void put(uint8_t *at, uint32_t value, uint32_t bytes)
{
    for (uint32_t i = 0; i < bytes; i++) {
        at[i] = (uint8_t) (value >> (8U * (bytes - 1U - i)));
    }
}

/* The next of a series of bytes no two frames share. */
static uint8_t next_byte(uint32_t *state)
{
    *state = *state * 1103515245U + 12345U;

    return (uint8_t) (*state >> 16);
}

static void make(uint8_t *frame, const uint8_t *to, const uint8_t *from, uint32_t length,
                 uint32_t copies, uint32_t number, uint32_t copy)
{
    uint32_t state = number;

    for (uint32_t i = 0; i < NET_ADDRESS_SIZE; i++) {
        frame[i] = to[i];
        frame[NET_ADDRESS_SIZE + i] = from[i];
    }
    put(frame + AT_ETHERTYPE, ETHERTYPE, 2);
    put(frame + AT_COPIES, copies, 2);
    put(frame + AT_COPY, copy, 4);
    put(frame + AT_NUMBER, number, 4);
    for (uint32_t i = NETPEER_FRAME_MIN; i < length; i++) {
        frame[i] = next_byte(&state);
    }
}

void netpeer_make(uint8_t *frame, uint32_t length, uint32_t copies, uint32_t number)
{
    make(frame, peer_address, netkit_info->address, length, copies, number, 0);
}

bool netpeer_came_back(const uint8_t *frame, uint32_t received, uint32_t length, uint32_t copies,
                       uint32_t number, uint32_t copy)
{
    static uint8_t expected[NET_BUFFER_SIZE];
    uint32_t on_the_wire = length < NET_FRAME_MIN ? NET_FRAME_MIN : length;

    if (received != on_the_wire) {
        return false;
    }
    make(expected, netkit_info->address, peer_address, length, copies, number, copy);
    for (uint32_t i = length; i < on_the_wire; i++) {
        expected[i] = 0;
    }
    for (uint32_t i = 0; i < on_the_wire; i++) {
        if (frame[i] != expected[i]) {
            return false;
        }
    }

    return true;
}
