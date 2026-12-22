/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RTL8139_RX_RING_H_
#define _RTL8139_RX_RING_H_

/*
 * The arithmetic of the RTL8139's receive ring (ADR-692), apart from the
 * card so that the host tests hold it.
 *
 * The card writes every frame at the next offset that is a multiple of four:
 * a header of two 16-bit words, what became of the frame and its length with
 * its 4-byte CRC, then the frame and the CRC. A frame that reaches the
 * ring's end goes on past it, as the driver asks, so each is in one piece.
 */

#include <stdint.h>

#define RTL8139_RING_SIZE 0x8000U
#define RTL8139_RING_HEADER 4U

typedef enum
{
    /* A frame, whole. */
    Rtl8139RingFrame,
    /* One that the card is still writing: it interrupts once it has. */
    Rtl8139RingUnfinished,
    /* No header the card writes: the place in the ring is lost. */
    Rtl8139RingBroken
} rtl8139_ring_t;

/**
 * @brief The bytes the card has written past @p offset, given its own place in the ring
 */
uint32_t rtl8139_ring_unread(uint32_t offset, uint32_t written);

/**
 * @brief Judge a header, read after @p unread was
 *
 * @param header Its two words, the first in the low half
 * @param length_out The frame's bytes without the CRC, for a whole frame alone
 */
rtl8139_ring_t rtl8139_ring_frame(uint32_t header, uint32_t unread, uint32_t *length_out);

/**
 * @brief Where the next header is, after a frame of @p length bytes whose header is at @p offset
 */
uint32_t rtl8139_ring_after(uint32_t offset, uint32_t length);

/**
 * @brief What tells the card that everything before @p offset has been read
 */
uint16_t rtl8139_ring_read_pointer(uint32_t offset);

#endif /* _RTL8139_RX_RING_H_ */
