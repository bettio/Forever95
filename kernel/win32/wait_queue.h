/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _WAIT_QUEUE_H_
#define _WAIT_QUEUE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * The threads waiting for one object, oldest first (ADR-067). The queue is
 * threaded through the waiters themselves, so it never fills, taking one
 * thread out of it is as cheap as taking the first, and whoever wakes
 * waiters reaches exactly those, without looking at any other thread. A
 * thread waits for one thing at a time, so it is on one queue at most.
 *
 * Zeroed memory is an empty queue and a thread on none, which is how a new
 * thread and a new object start. Blocking and waking are the scheduler's:
 * this only keeps the order.
 */

struct Thread;

typedef struct WaitQueue
{
    struct Thread *head;
    struct Thread *tail;
    uint32_t count;
} WaitQueue;

/* A thread's place on the queue it waits on. */
typedef struct
{
    WaitQueue *queue;
    struct Thread *next;
    struct Thread *prev;
} WaitQueueLink;

/**
 * @brief Start with nothing waiting
 */
void wait_queue_init(WaitQueue *queue);

/**
 * @brief Put a thread behind every other waiter
 *
 * @return false when the thread is on a queue already, and nothing changes
 */
bool wait_queue_push(WaitQueue *queue, struct Thread *thread);

/**
 * @brief Take out the thread that has waited longest
 *
 * @return The thread, or NULL when none waits
 */
struct Thread *wait_queue_pop(WaitQueue *queue);

/**
 * @brief Take a thread off whichever queue it is on
 *
 * The others keep their order. For a wait that ends some other way than its
 * object waking it: a timeout, or its process ending.
 *
 * @return false when it was on none
 */
bool wait_queue_leave(struct Thread *thread);

/**
 * @brief The queue a thread waits on, or NULL
 */
WaitQueue *wait_queue_of(const struct Thread *thread);

/**
 * @brief How many threads wait
 */
size_t wait_queue_count(const WaitQueue *queue);

#ifdef __cplusplus
}
#endif

#endif /* _WAIT_QUEUE_H_ */
