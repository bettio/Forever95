/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "netkit.h"

#include <stddef.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "sddf/network/queue.h"
#include "test_print.h"

/* Reached only when the driver has stopped, so long enough for a host that is hard at work. */
#define SENT_MS 5000U

/* Written by the start list from its setvars. */
uintptr_t shared_at;
uintptr_t rx_data_at;
uintptr_t rx_data_paddr;
uintptr_t tx_data_at;
uintptr_t tx_data_paddr;

NetInfo *netkit_info;

static net_queue_handle_t rx_queue;
static net_queue_handle_t tx_queue;

void netkit_say(const char *what, uint32_t value)
{
    microkit_dbg_puts(what);
    test_print_number(value);
    microkit_dbg_puts("\n");
}

bool netkit_open(void)
{
    netkit_info = (NetInfo *) (shared_at + NET_SHARED_INFO);
    if (netkit_info->card != NET_CARD_READY) {
        microkit_dbg_puts("no card\n");
        return false;
    }
    netkit_say("a card, link ", netkit_info->link);

    net_queue_init(&rx_queue, (net_queue_t *) (shared_at + NET_SHARED_RX_FREE),
                   (net_queue_t *) (shared_at + NET_SHARED_RX_ACTIVE), NET_BUFFERS);
    net_queue_init(&tx_queue, (net_queue_t *) (shared_at + NET_SHARED_TX_FREE),
                   (net_queue_t *) (shared_at + NET_SHARED_TX_ACTIVE), NET_BUFFERS);
    netkit_info->empty_asked++;
    microkit_notify(NET_RX_CHANNEL);
    while (*(volatile uint32_t *) &netkit_info->empty_done != netkit_info->empty_asked) {
        if (!forever95_wait_channel(NET_RX_CHANNEL, SENT_MS)) {
            microkit_dbg_puts("the rings were not emptied\n");
            return false;
        }
    }
    net_buffers_init(&rx_queue, rx_data_paddr);
    net_buffers_init(&tx_queue, tx_data_paddr);
    microkit_notify(NET_RX_CHANNEL);

    return true;
}

/* False when the driver said nothing for so long, though it may have given them back. */
static bool wait_for_buffers(uint32_t count)
{
    net_request_signal_free(&tx_queue);
    while (net_queue_length(tx_queue.free) < count) {
        if (!forever95_wait_channel(NET_TX_CHANNEL, SENT_MS)) {
            return false;
        }
        net_request_signal_free(&tx_queue);
    }
    net_cancel_signal_free(&tx_queue);

    return true;
}

uint8_t *netkit_buffer(void)
{
    net_buff_desc_t buffer;

    if (!wait_for_buffers(1) || net_dequeue_free(&tx_queue, &buffer) != 0) {
        return NULL;
    }

    /* One sent with a skew comes back with it. */
    uint32_t place = ((uint32_t) buffer.io_or_offset - (uint32_t) tx_data_paddr) / NET_BUFFER_SIZE;

    return (uint8_t *) (tx_data_at + (uintptr_t) (place % NET_BUFFERS) * NET_BUFFER_SIZE);
}

void netkit_send_at(const uint8_t *buffer, uint32_t length, uint32_t skew)
{
    net_buff_desc_t frame = {(uint64_t) ((uintptr_t) buffer - tx_data_at + tx_data_paddr) + skew,
                             (uint16_t) length, 0};

    (void) net_enqueue_active(&tx_queue, frame);
    if (net_require_signal_active(&tx_queue)) {
        net_cancel_signal_active(&tx_queue);
        microkit_notify(NET_TX_CHANNEL);
    }
}

void netkit_send(const uint8_t *buffer, uint32_t length)
{
    netkit_send_at(buffer, length, 0);
}

bool netkit_all_sent(void)
{
    return wait_for_buffers(NET_BUFFERS);
}

const uint8_t *netkit_receive(uint32_t *length_out, uint32_t milliseconds)
{
    net_buff_desc_t buffer;

    net_request_signal_active(&rx_queue);
    while (net_dequeue_active(&rx_queue, &buffer) != 0) {
        if (!forever95_wait_channel(NET_RX_CHANNEL, milliseconds)) {
            return NULL;
        }
        net_request_signal_active(&rx_queue);
    }
    net_cancel_signal_active(&rx_queue);
    *length_out = buffer.len;

    return (const uint8_t *) (rx_data_at + (uintptr_t) (buffer.io_or_offset - rx_data_paddr));
}

void netkit_done(const uint8_t *frame)
{
    net_buff_desc_t buffer = {(uint64_t) ((uintptr_t) frame - rx_data_at + rx_data_paddr), 0, 0};

    (void) net_enqueue_free(&rx_queue, buffer);
    if (net_require_signal_free(&rx_queue)) {
        net_cancel_signal_free(&rx_queue);
        microkit_notify(NET_RX_CHANNEL);
    }
}
