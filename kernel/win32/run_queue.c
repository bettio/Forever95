/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "run_queue.h"

#include "libk.h"

static uint32_t position(const RunQueue *queue, uint32_t index)
{
    return (queue->head + index) % RUN_QUEUE_CAPACITY;
}

void run_queue_init(RunQueue *queue)
{
    memset(queue, 0, sizeof(*queue));
}

bool run_queue_push(RunQueue *queue, Thread *thread)
{
    if (queue->len == RUN_QUEUE_CAPACITY || run_queue_contains(queue, thread)) {
        return false;
    }

    queue->threads[position(queue, queue->len)] = thread;
    queue->len++;

    return true;
}

bool run_queue_push_front(RunQueue *queue, Thread *thread)
{
    if (queue->len == RUN_QUEUE_CAPACITY || run_queue_contains(queue, thread)) {
        return false;
    }

    queue->head = (queue->head + RUN_QUEUE_CAPACITY - 1U) % RUN_QUEUE_CAPACITY;
    queue->threads[queue->head] = thread;
    queue->len++;

    return true;
}

Thread *run_queue_pop(RunQueue *queue)
{
    if (queue->len == 0) {
        return NULL;
    }

    Thread *thread = queue->threads[queue->head];

    queue->threads[queue->head] = NULL;
    queue->head = position(queue, 1);
    queue->len--;

    return thread;
}

bool run_queue_remove(RunQueue *queue, const Thread *thread)
{
    for (uint32_t i = 0; i < queue->len; i++) {
        if (queue->threads[position(queue, i)] != thread) {
            continue;
        }

        for (uint32_t j = i; j + 1 < queue->len; j++) {
            queue->threads[position(queue, j)] = queue->threads[position(queue, j + 1)];
        }

        queue->len--;
        queue->threads[position(queue, queue->len)] = NULL;

        return true;
    }

    return false;
}

bool run_queue_contains(const RunQueue *queue, const Thread *thread)
{
    for (uint32_t i = 0; i < queue->len; i++) {
        if (queue->threads[position(queue, i)] == thread) {
            return true;
        }
    }

    return false;
}

size_t run_queue_count(const RunQueue *queue)
{
    return queue->len;
}
