/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RING_H_
#define _RING_H_

/*
 * A queue between two components in a region they share, in sDDF's style:
 * one component only adds and the other only takes, each through a counter of
 * its own that only grows, so neither ever writes what the other does. The
 * one that takes asks to be notified before it waits, and the one that adds
 * notifies only when asked, then clears the request: a notification for every
 * batch the other waits for, never one for every entry.
 *
 * On one processor, with the kernel switching only between instructions,
 * keeping the compiler from moving memory accesses across the publishing
 * store is all the ordering there is to keep.
 */

#include <stdbool.h>
#include <stdint.h>

#define RING_CAPACITY 8U

typedef struct
{
    uint32_t id;
    uint32_t value;
} RingEntry;

typedef struct
{
    /* The taker's: how many it has taken. */
    volatile uint32_t head;
    /* The adder's: how many it has added. */
    volatile uint32_t tail;
    /* The taker's request to be notified of what comes next. */
    volatile uint32_t wants_signal;
    uint32_t capacity;
    RingEntry entries[RING_CAPACITY];
} Ring;

static inline void ring_barrier(void)
{
    __asm__ __volatile__("" : : : "memory");
}

static inline bool ring_empty(const Ring *ring)
{
    return ring->head == ring->tail;
}

static inline bool ring_full(const Ring *ring)
{
    return ring->tail - ring->head == ring->capacity;
}

static inline bool ring_add(Ring *ring, RingEntry entry)
{
    if (ring_full(ring)) {
        return false;
    }
    ring->entries[ring->tail % ring->capacity] = entry;
    ring_barrier();
    ring->tail = ring->tail + 1;

    return true;
}

static inline bool ring_take(Ring *ring, RingEntry *entry)
{
    if (ring_empty(ring)) {
        return false;
    }
    *entry = ring->entries[ring->head % ring->capacity];
    ring_barrier();
    ring->head = ring->head + 1;

    return true;
}

/* The taker, about to wait: notify me of the next entry. */
static inline void ring_request_signal(Ring *ring)
{
    ring->wants_signal = 1;
    ring_barrier();
}

/* The adder: whether the taker asked, which this answer clears. */
static inline bool ring_take_signal_request(Ring *ring)
{
    if (ring->wants_signal == 0) {
        return false;
    }
    ring->wants_signal = 0;
    ring_barrier();

    return true;
}

/* How the client and the server share the queues' region. */
typedef struct
{
    Ring requests;
    Ring responses;
    /* What the client found, which the test reads: it prints no verdicts. */
    volatile uint32_t answered;
    volatile uint32_t out_of_order;
    volatile uint32_t wrong;
    volatile uint32_t client_notifications;
    volatile uint32_t server_notifications;
} Queues;

#define QUEUE_REQUESTS 50U
#define QUEUE_LABEL_CAPACITY 1U

/* What the server answers a request with. */
static inline uint32_t queue_answer(uint32_t value)
{
    return value * 3U + 1U;
}

#endif /* _RING_H_ */
