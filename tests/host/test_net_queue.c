/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "forever95/net_info.h"
#include "sddf/network/queue.h"

/*
 * sDDF's network rings (ADR-691), as both sides use them: every index moves
 * through its wrap at 16 bits, many times the capacity, while the rings are
 * full, empty and between.
 */

#define CAPACITY 4U
/* Where a ring's indexes start, so that filling it once passes their wrap. */
#define NEAR_WRAP 0xFFFEU

static union
{
    net_queue_t queue;
    uint8_t bytes[sizeof(net_queue_t) + CAPACITY * sizeof(net_buff_desc_t)];
} free_ring, active_ring;

static void rings(net_queue_handle_t *queue, uint16_t start)
{
    memset(&free_ring, 0, sizeof(free_ring));
    memset(&active_ring, 0, sizeof(active_ring));
    free_ring.queue.head = start;
    free_ring.queue.tail = start;
    active_ring.queue.head = start;
    active_ring.queue.tail = start;
    net_queue_init(queue, &free_ring.queue, &active_ring.queue, CAPACITY);
}

static net_buff_desc_t frame(uint32_t number)
{
    net_buff_desc_t buffer = {0x100000U + number * NET_BUFFER_SIZE, (uint16_t) (60U + number), 0};

    return buffer;
}

static void check_net_layout(void)
{
    host_expect("a ring's header, as sDDF lays it out",
                offsetof(net_queue_t, tail) == 0 && offsetof(net_queue_t, head) == 2 &&
                    offsetof(net_queue_t, consumer_signalled) == 4 &&
                    offsetof(net_queue_t, buffers) == 8);
    host_expect("a buffer's length after its address", offsetof(net_buff_desc_t, len) == 8);
    host_expect("the four rings and the information, a page each",
                sizeof(NetInfo) <= NET_SHARED_RX_FREE &&
                    NET_SHARED_TX_ACTIVE + 0x1000U == NET_SHARED_SIZE);
    host_expect("a capacity the indexes' wrap divides by", 0x10000U % NET_BUFFERS == 0);
}

/* Filled, refused one more, and emptied in order, from an index near the wrap and one far. */
static void check_net_fill(uint16_t start)
{
    net_queue_handle_t queue;
    net_buff_desc_t out = {0, 0, 0};

    rings(&queue, start);
    host_expect("both empty", net_queue_empty_free(&queue) && net_queue_empty_active(&queue));
    host_expect("nothing to take",
                net_dequeue_free(&queue, &out) == -1 && net_dequeue_active(&queue, &out) == -1);
    for (uint32_t i = 0; i < CAPACITY; i++) {
        host_expect("room", !net_queue_full_free(&queue) && !net_queue_full_active(&queue));
        host_expect("one added", net_enqueue_free(&queue, frame(i)) == 0 &&
                                     net_enqueue_active(&queue, frame(10U + i)) == 0);
        host_expect_u32("the free ring's length", net_queue_length(queue.free), i + 1U);
        host_expect_u32("the active ring's length", net_queue_length(queue.active), i + 1U);
    }
    host_expect("both full", net_queue_full_free(&queue) && net_queue_full_active(&queue));
    host_expect("one more refused", net_enqueue_free(&queue, frame(99)) == -1 &&
                                        net_enqueue_active(&queue, frame(99)) == -1);
    for (uint32_t i = 0; i < CAPACITY; i++) {
        host_expect("a free buffer taken", net_dequeue_free(&queue, &out) == 0);
        host_expect("in order", out.io_or_offset == frame(i).io_or_offset);
        host_expect("a frame taken", net_dequeue_active(&queue, &out) == 0);
        host_expect("in order, with its length", out.io_or_offset == frame(10U + i).io_or_offset &&
                                                     out.len == frame(10U + i).len);
    }
    host_expect("both empty again", net_queue_empty_free(&queue) && net_queue_empty_active(&queue));
}

/* Each side's wish to be notified is its own ring's, and starts as asked for. */
static void check_net_signals(void)
{
    net_queue_handle_t queue;

    rings(&queue, 0);
    host_expect("asked for at first",
                net_require_signal_free(&queue) && net_require_signal_active(&queue));
    net_cancel_signal_free(&queue);
    host_expect("the free ring's called off",
                !net_require_signal_free(&queue) && net_require_signal_active(&queue));
    net_cancel_signal_active(&queue);
    net_request_signal_free(&queue);
    host_expect("the active ring's called off",
                net_require_signal_free(&queue) && !net_require_signal_active(&queue));
    net_request_signal_active(&queue);
    host_expect("asked for again", net_require_signal_active(&queue));
}

static void check_net_buffers(void)
{
    net_queue_handle_t queue;
    net_buff_desc_t out = {0, 0, 0};

    rings(&queue, NEAR_WRAP);
    net_buffers_init(&queue, 0x200000U);
    host_expect("a region's buffers fill the free ring", net_queue_full_free(&queue));
    for (uint32_t i = 0; i < CAPACITY; i++) {
        host_expect("each at its place, empty",
                    net_dequeue_free(&queue, &out) == 0 &&
                        out.io_or_offset == 0x200000U + i * NET_BUFFER_SIZE && out.len == 0);
    }
}

void test_net_queue(void)
{
    check_net_layout();
    check_net_fill(0);
    check_net_fill(NEAR_WRAP);
    check_net_signals();
    check_net_buffers();
}
