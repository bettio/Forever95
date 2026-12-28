/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_INFO_H_
#define _FOREVER95_NET_INFO_H_

/*
 * What a network driver shares with its one client beside the two data
 * regions (ADR-691): a page of what sDDF's network class has no place for,
 * the card's address, its link and the driver's counters, and then the
 * class's four rings, a page each. The driver writes the first page alone,
 * but for two words of the client's.
 *
 * Either may end and be started again (ADR-699), so no ring is used before
 * both know that it is empty. The client raises empty_asked and notifies the
 * driver on the receive channel; the driver takes back what the card has,
 * empties all four rings, answers with the same number in empty_done and
 * notifies the client, which owns every buffer then and fills both free rings.
 * It does so when it starts, and whenever it finds that the driver has started
 * since, which starts tells.
 */

#include <stdint.h>

#include "sddf/network/queue.h"

#define NET_SHARED_INFO 0x0000U
#define NET_SHARED_RX_FREE 0x1000U
#define NET_SHARED_RX_ACTIVE 0x2000U
#define NET_SHARED_TX_FREE 0x3000U
#define NET_SHARED_TX_ACTIVE 0x4000U
#define NET_SHARED_SIZE 0x5000U

/* The buffers of each direction, and the rings' capacity. */
#define NET_BUFFERS 64U
#define NET_DATA_SIZE (NET_BUFFERS * NET_BUFFER_SIZE)

/* The driver's channels to its client, by the ring pair each is about. */
#define NET_RX_CHANNEL 0U
#define NET_TX_CHANNEL 1U

/* An Ethernet frame without its CRC: its header alone, the least sent, and the most. */
#define NET_FRAME_HEADER 14U
#define NET_FRAME_MIN 60U
#define NET_FRAME_MAX 1514U

#define NET_ADDRESS_SIZE 6U

/* What the driver found: nothing yet, no card it can serve, or a card at work. */
#define NET_CARD_UNKNOWN 0U
#define NET_CARD_NONE 1U
#define NET_CARD_READY 2U

/* The frames wanted beside those to the card's own address and to everybody: to any group of
 * machines, and everybody's to whomever. */
#define NET_WANTS_GROUPS 0x1U
#define NET_WANTS_ALL 0x2U

typedef struct
{
    uint32_t card;
    /* 1 with a link. A change is told on the receive channel. */
    uint32_t link;
    uint8_t address[NET_ADDRESS_SIZE];
    uint8_t reserved[2];
    uint32_t rx_frames;
    /* Times a frame waited in the card's own memory, the client holding every buffer. */
    uint32_t rx_waits;
    /* Times the card said that it had no room for a frame. */
    uint32_t rx_overflows;
    uint32_t tx_frames;
    /* Frames lost in the card: it gave up on them, or was reset with them in it. */
    uint32_t tx_errors;
    /* Frames given back unsent: no link, or no frame the card could send. */
    uint32_t tx_dropped;
    /* Times the driver had to reset its card and start it again. */
    uint32_t restarts;
    /* How often the driver has started, and the last time it emptied the rings. */
    uint32_t starts;
    uint32_t empty_done;
    /* The client's: raised to have the rings emptied. */
    uint32_t empty_asked;
    /* The client's: NET_WANTS_*, told on the receive channel. A driver that starts again finds it.
     */
    uint32_t wanted;
} NetInfo;

_Static_assert(sizeof(net_queue_t) + NET_BUFFERS * sizeof(net_buff_desc_t) <=
                   NET_SHARED_RX_ACTIVE - NET_SHARED_RX_FREE,
               "a ring fits its page");

#endif /* _FOREVER95_NET_INFO_H_ */
