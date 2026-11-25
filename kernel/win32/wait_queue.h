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
 * threaded through wait blocks the waiters own, so it never fills, taking
 * one waiter out of it is as cheap as taking the first, and whoever wakes
 * waiters reaches exactly those, without looking at any other thread.
 *
 * A thread waits through one block, kept in the thread, or through several
 * at once, one a queue (ADR-223): WaitForMultipleObjects's blocks live on
 * the waiter's own kernel stack, which stays put while it is blocked. Being
 * taken off any one of its queues takes a thread off all of them, and the
 * thread remembers which block it was taken by.
 *
 * Zeroed memory is an empty queue and a thread on none, which is how a new
 * thread and a new object start. Blocking and waking are the scheduler's:
 * this only keeps the order.
 */

struct Thread;
struct WaitBlock;

typedef struct WaitQueue
{
    struct WaitBlock *head;
    struct WaitBlock *tail;
    uint32_t count;
} WaitQueue;

/* A thread's place on one queue it waits on. */
typedef struct WaitBlock
{
    WaitQueue *queue;
    struct WaitBlock *next;
    struct WaitBlock *prev;
    struct Thread *thread;
    /* Its place among the thread's blocks, which the thread is told when taken by it. */
    uint32_t index;
} WaitBlock;

/*
 * What the queues keep in each thread: its own block, the blocks it waits
 * through now, and the index of the block it was last taken by.
 */
typedef struct
{
    WaitBlock own;
    WaitBlock *blocks;
    uint32_t count;
    uint32_t taken_by;
} WaitQueueLink;

/**
 * @brief Start with nothing waiting
 */
void wait_queue_init(WaitQueue *queue);

/**
 * @brief Put a thread behind every other waiter, through its own block
 *
 * @return false when the thread waits already, and nothing changes
 */
bool wait_queue_push(WaitQueue *queue, struct Thread *thread);

/**
 * @brief Put a thread behind every other waiter of several queues at once
 *
 * Block i goes on queues[i] and is the thread's index i. The blocks must
 * stay where they are until the thread is taken off them.
 *
 * @return false when the thread waits already, or count is 0, and nothing changes
 */
bool wait_queue_push_many(struct Thread *thread, WaitBlock *blocks, WaitQueue *const *queues,
                          uint32_t count);

/**
 * @brief Take out the thread that has waited longest
 *
 * It leaves every other queue it waits on too.
 *
 * @return The thread, or NULL when none waits
 */
struct Thread *wait_queue_pop(WaitQueue *queue);

/**
 * @brief The thread that has waited longest, left where it is
 */
struct Thread *wait_queue_first(const WaitQueue *queue);

/**
 * @brief Take a thread off every queue it is on
 *
 * The others keep their order. For a wait that ends some other way than its
 * object waking it: a timeout, or its process ending.
 *
 * @return false when it was on none
 */
bool wait_queue_leave(struct Thread *thread);

/**
 * @brief The first queue a thread waits on, or NULL
 */
WaitQueue *wait_queue_of(const struct Thread *thread);

/**
 * @brief The index of the block a thread was last taken off a queue by
 */
uint32_t wait_queue_taken_by(const struct Thread *thread);

/**
 * @brief How many threads wait
 */
size_t wait_queue_count(const WaitQueue *queue);

#ifdef __cplusplus
}
#endif

#endif /* _WAIT_QUEUE_H_ */
