/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "rx_ring.h"

#define CRC_SIZE 4U

/* A header's first word: the frame is good, and what can be wrong with it. */
#define STATUS_GOOD 0x0001U
#define STATUS_ERRORS 0x003EU
/* The length the card writes first, in place of one it does not know yet. */
#define LENGTH_UNFINISHED 0xFFF0U
/* Ethernet's least and most, and a VLAN's tag. */
#define LENGTH_MIN 64U
#define LENGTH_MAX 1522U

/* The card counts from 16 bytes before the place it means. */
#define READ_POINTER_BIAS 16U

uint32_t rtl8139_ring_unread(uint32_t offset, uint32_t written)
{
    return (written - offset) % RTL8139_RING_SIZE;
}

rtl8139_ring_t rtl8139_ring_frame(uint32_t header, uint32_t unread, uint32_t *length_out)
{
    uint32_t status = header & 0xFFFFU;
    uint32_t length = header >> 16;

    if (unread < RTL8139_RING_HEADER || length == LENGTH_UNFINISHED) {
        return Rtl8139RingUnfinished;
    }
    if ((status & (STATUS_GOOD | STATUS_ERRORS)) != STATUS_GOOD || length < LENGTH_MIN ||
        length > LENGTH_MAX) {
        return Rtl8139RingBroken;
    }
    if (RTL8139_RING_HEADER + length > unread) {
        return Rtl8139RingUnfinished;
    }
    *length_out = length - CRC_SIZE;

    return Rtl8139RingFrame;
}

uint32_t rtl8139_ring_after(uint32_t offset, uint32_t length)
{
    uint32_t end = offset + RTL8139_RING_HEADER + length + CRC_SIZE;

    return ((end + 3U) & ~3U) % RTL8139_RING_SIZE;
}

uint16_t rtl8139_ring_read_pointer(uint32_t offset)
{
    return (uint16_t) (offset - READ_POINTER_BIAS);
}
