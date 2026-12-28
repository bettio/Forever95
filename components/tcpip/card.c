/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "card.h"

#include <stddef.h>

#include "sddf/network/queue.h"

/* How many frames are taken before the stack gets to look at them: half the buffers. */
#define FRAMES_AT_ONCE (NET_BUFFERS / 2U)

static NetInfo *info;
static const CardRegions *regions;
static const CardClient *client;
static net_queue_handle_t rx_queue;
static net_queue_handle_t tx_queue;

/* The start of the driver's that this side has begun anew for, and whether the rings are ready. */
static uint32_t starts_known;
static bool rings_ready;
static bool link_known;

/* The buffer card_place() gave, and whether it had none for somebody. */
static net_buff_desc_t placed;
static bool places_wanted;

static void begin_anew(void)
{
    starts_known = info->starts;
    rings_ready = false;
    info->empty_asked++;
    THREAD_MEMORY_RELEASE();
    client->notify_driver(NET_RX_CHANNEL);
}

const NetInfo *card_start(const CardRegions *with, const CardClient *of)
{
    regions = with;
    client = of;
    info = (NetInfo *) (regions->shared_at + NET_SHARED_INFO);
    if (info->card != NET_CARD_READY) {
        return NULL;
    }

    net_queue_init(&rx_queue, (net_queue_t *) (regions->shared_at + NET_SHARED_RX_FREE),
                   (net_queue_t *) (regions->shared_at + NET_SHARED_RX_ACTIVE), NET_BUFFERS);
    net_queue_init(&tx_queue, (net_queue_t *) (regions->shared_at + NET_SHARED_TX_FREE),
                   (net_queue_t *) (regions->shared_at + NET_SHARED_TX_ACTIVE), NET_BUFFERS);
    link_known = false;
    places_wanted = false;
    begin_anew();

    return info;
}

/* The driver has emptied the rings: every buffer goes into the free ones. */
static void fill_rings(void)
{
    net_buffers_init(&rx_queue, regions->rx_data_paddr);
    net_buffers_init(&tx_queue, regions->tx_data_paddr);
    /* Its word about buffers it is done with is wanted only once there are none. */
    net_cancel_signal_free(&tx_queue);
    rings_ready = true;
    client->notify_driver(NET_RX_CHANNEL);
}

/* Where a buffer the driver names is here, or NULL for one that is none. */
static uint8_t *at(const net_buff_desc_t *buffer, uintptr_t region_at, uintptr_t region_paddr)
{
    uint64_t offset = buffer->io_or_offset - region_paddr;

    if (offset >= NET_DATA_SIZE || offset % NET_BUFFER_SIZE != 0 || buffer->len > NET_BUFFER_SIZE) {
        return NULL;
    }

    return (uint8_t *) (region_at + (uintptr_t) offset);
}

static bool receive(void)
{
    net_buff_desc_t buffer;
    uint32_t taken = 0;

    /* The driver is asked to tell of new ones before the look, so that none comes behind it unsaid.
     */
    net_request_signal_active(&rx_queue);
    while (taken < FRAMES_AT_ONCE && net_dequeue_active(&rx_queue, &buffer) == 0) {
        const uint8_t *frame = at(&buffer, regions->rx_data_at, regions->rx_data_paddr);

        taken++;
        if (frame == NULL) {
            continue;
        }
        client->received(frame, buffer.len);
        buffer.len = 0;
        (void) net_enqueue_free(&rx_queue, buffer);
    }
    if (taken != 0 && net_require_signal_free(&rx_queue)) {
        net_cancel_signal_free(&rx_queue);
        client->notify_driver(NET_RX_CHANNEL);
    }

    return taken == FRAMES_AT_ONCE;
}

bool card_serve(void)
{
    if (info->starts != starts_known) {
        begin_anew();
    }
    if (!rings_ready) {
        if (*(volatile uint32_t *) &info->empty_done != info->empty_asked) {
            return false;
        }
        fill_rings();
    }

    bool link = info->link != 0;

    if (link != link_known) {
        link_known = link;
        client->link(link);
    }

    bool more = receive();

    if (places_wanted && !net_queue_empty_free(&tx_queue)) {
        places_wanted = false;
        client->ready();
    }

    return more;
}

void card_want(uint32_t frames)
{
    if (info->wanted != frames) {
        info->wanted = frames;
        THREAD_MEMORY_RELEASE();
        client->notify_driver(NET_RX_CHANNEL);
    }
}

uint8_t *card_place(void)
{
    if (rings_ready && net_dequeue_free(&tx_queue, &placed) != 0) {
        /* The driver tells of the next one it is done with, unless it has done so just now. */
        net_request_signal_free(&tx_queue);
        if (net_dequeue_free(&tx_queue, &placed) != 0) {
            places_wanted = true;
            return NULL;
        }
        net_cancel_signal_free(&tx_queue);
    }
    if (!rings_ready) {
        places_wanted = true;
        return NULL;
    }

    return at(&placed, regions->tx_data_at, regions->tx_data_paddr);
}

void card_send(uint32_t length)
{
    placed.len = (uint16_t) length;
    (void) net_enqueue_active(&tx_queue, placed);
    if (net_require_signal_active(&tx_queue)) {
        net_cancel_signal_active(&tx_queue);
        client->notify_driver(NET_TX_CHANNEL);
    }
}
