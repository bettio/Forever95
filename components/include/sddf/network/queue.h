/*
 * Copyright 2022, UNSW
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: BSD-2-Clause
 *
 * Most of it is sDDF's (include/sddf/network/queue.h), changed for Forever95.
 *
 * STYLE EXCEPTION: the names below are sDDF's network class (net_buff_desc_t,
 * net_enqueue_free, ...), so that sDDF's network code builds against them
 * unchanged.
 */

#ifndef _SDDF_NETWORK_QUEUE_H_
#define _SDDF_NETWORK_QUEUE_H_

/*
 * sDDF's network queues (ADR-691): for each direction a pair of rings, the
 * buffers free to be filled and those that hold a frame, each added to by
 * one side at its tail and taken from by the other at its head. A driver
 * takes free buffers and gives back received frames in one pair; in the
 * other it takes frames to send and gives their buffers back.
 *
 * Whoever adds to a ring notifies the side that takes from it only when that
 * side has asked for it, so nobody is notified of what it is about to find.
 * Having found a ring empty, a side asks, and then has to look once more.
 *
 * Layouts are sDDF's. The indexes run on past the capacity, which has to be
 * a power of two, and wrap at 16 bits.
 */

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "sddf/network/constants.h"
#include "sddf/util/fence.h"

typedef struct net_buff_desc
{
    /* The buffer's physical address towards a driver, its offset towards a virtualiser's client. */
    uint64_t io_or_offset;
    /* The frame's bytes, without its CRC. */
    uint16_t len;
    /* Whose region the buffer is in, for sDDF's switch; 0 here. */
    uint8_t oid : 6;
} net_buff_desc_t;

typedef struct net_queue
{
    uint16_t tail;
    uint16_t head;
    /* 0 when the side that takes from the ring asks to be notified. */
    uint32_t consumer_signalled;
    net_buff_desc_t buffers[];
} net_queue_t;

typedef struct net_queue_handle
{
    net_queue_t *free;
    net_queue_t *active;
    uint32_t capacity;
} net_queue_handle_t;

static inline void net_queue_init(net_queue_handle_t *queue, net_queue_t *free, net_queue_t *active,
                                  uint32_t capacity)
{
    queue->free = free;
    queue->active = active;
    queue->capacity = capacity;
}

static inline uint16_t net_queue_length(net_queue_t *queue)
{
    return (uint16_t) (queue->tail - queue->head);
}

static inline bool net_queue_empty_free(net_queue_handle_t *queue)
{
    return net_queue_length(queue->free) == 0;
}

static inline bool net_queue_empty_active(net_queue_handle_t *queue)
{
    return net_queue_length(queue->active) == 0;
}

static inline bool net_queue_full_free(net_queue_handle_t *queue)
{
    return net_queue_length(queue->free) == queue->capacity;
}

static inline bool net_queue_full_active(net_queue_handle_t *queue)
{
    return net_queue_length(queue->active) == queue->capacity;
}

/* 0, or -1 when the ring is full. The buffer is written before the tail says so. */
static inline int net_enqueue_free(net_queue_handle_t *queue, net_buff_desc_t buffer)
{
    if (net_queue_full_free(queue)) {
        return -1;
    }

    queue->free->buffers[queue->free->tail % queue->capacity] = buffer;
    THREAD_MEMORY_RELEASE();
    queue->free->tail++;

    return 0;
}

static inline int net_enqueue_active(net_queue_handle_t *queue, net_buff_desc_t buffer)
{
    if (net_queue_full_active(queue)) {
        return -1;
    }

    queue->active->buffers[queue->active->tail % queue->capacity] = buffer;
    THREAD_MEMORY_RELEASE();
    queue->active->tail++;

    return 0;
}

/* 0, or -1 when the ring is empty. The buffer is read before the head gives its place up. */
static inline int net_dequeue_free(net_queue_handle_t *queue, net_buff_desc_t *buffer)
{
    if (net_queue_empty_free(queue)) {
        return -1;
    }

    THREAD_MEMORY_ACQUIRE();
    *buffer = queue->free->buffers[queue->free->head % queue->capacity];
    THREAD_MEMORY_RELEASE();
    queue->free->head++;

    return 0;
}

static inline int net_dequeue_active(net_queue_handle_t *queue, net_buff_desc_t *buffer)
{
    if (net_queue_empty_active(queue)) {
        return -1;
    }

    THREAD_MEMORY_ACQUIRE();
    *buffer = queue->active->buffers[queue->active->head % queue->capacity];
    THREAD_MEMORY_RELEASE();
    queue->active->head++;

    return 0;
}

/* Every buffer of the region at @p base_addr into an empty free ring. */
static inline void net_buffers_init(net_queue_handle_t *queue, uintptr_t base_addr)
{
    for (uint32_t i = 0; i < queue->capacity; i++) {
        net_buff_desc_t buffer = {(uint64_t) base_addr + (uint64_t) NET_BUFFER_SIZE * i, 0, 0};

        (void) net_enqueue_free(queue, buffer);
    }
}

static inline void net_request_signal_free(net_queue_handle_t *queue)
{
    queue->free->consumer_signalled = 0;
    THREAD_MEMORY_FENCE();
}

static inline void net_request_signal_active(net_queue_handle_t *queue)
{
    queue->active->consumer_signalled = 0;
    THREAD_MEMORY_FENCE();
}

static inline void net_cancel_signal_free(net_queue_handle_t *queue)
{
    queue->free->consumer_signalled = 1;
    THREAD_MEMORY_FENCE();
}

static inline void net_cancel_signal_active(net_queue_handle_t *queue)
{
    queue->active->consumer_signalled = 1;
    THREAD_MEMORY_FENCE();
}

static inline bool net_require_signal_free(net_queue_handle_t *queue)
{
    THREAD_MEMORY_FENCE();

    return queue->free->consumer_signalled == 0;
}

static inline bool net_require_signal_active(net_queue_handle_t *queue)
{
    THREAD_MEMORY_FENCE();

    return queue->active->consumer_signalled == 0;
}

#endif /* _SDDF_NETWORK_QUEUE_H_ */
