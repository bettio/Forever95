/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RUN_QUEUE_H_
#define _RUN_QUEUE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "thread_pool.h"

/*
 * The threads waiting for the CPU, oldest first: one priority and plain round
 * robin (protected-runtime spec section 11.1). Every thread there can be fits
 * at once, so a push can only be refused for a thread that is already queued.
 */
#define RUN_QUEUE_CAPACITY THREAD_POOL_SIZE

typedef struct
{
    Thread *threads[RUN_QUEUE_CAPACITY];
    uint32_t head;
    uint32_t len;
} RunQueue;

/**
 * @brief Start with nothing queued
 */
void run_queue_init(RunQueue *queue);

/**
 * @brief Queue a thread behind every other
 *
 * @return false when it is queued already, and nothing changes
 */
bool run_queue_push(RunQueue *queue, Thread *thread);

/**
 * @brief Queue a thread ahead of every other
 *
 * For a thread just handed the kernel lock, which runs next (ADR-350).
 *
 * @return false when the queue is full or holds the thread already
 */
bool run_queue_push_front(RunQueue *queue, Thread *thread);

/**
 * @brief Take the thread that has waited longest
 *
 * @return The thread, or NULL when nothing is queued
 */
Thread *run_queue_pop(RunQueue *queue);

/**
 * @brief Take a thread out of the queue wherever it is
 *
 * The others keep their order.
 *
 * @return false when it was not queued
 */
bool run_queue_remove(RunQueue *queue, const Thread *thread);

/**
 * @brief Whether a thread is queued
 */
bool run_queue_contains(const RunQueue *queue, const Thread *thread);

/**
 * @brief How many threads are queued
 */
size_t run_queue_count(const RunQueue *queue);

#ifdef __cplusplus
}
#endif

#endif /* _RUN_QUEUE_H_ */
