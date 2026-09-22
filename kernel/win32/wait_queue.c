/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "wait_queue.h"

#include "thread_pool.h"

void wait_queue_init(WaitQueue *queue)
{
    queue->head = NULL;
    queue->tail = NULL;
    queue->count = 0;
}

bool wait_queue_push(WaitQueue *queue, Thread *thread)
{
    WaitQueueLink *link = &thread->wait.link;

    if (link->queue != NULL) {
        return false;
    }

    link->queue = queue;
    link->next = NULL;
    link->prev = queue->tail;

    if (queue->tail != NULL) {
        queue->tail->wait.link.next = thread;
    } else {
        queue->head = thread;
    }

    queue->tail = thread;
    queue->count++;

    return true;
}

bool wait_queue_leave(Thread *thread)
{
    WaitQueueLink *link = &thread->wait.link;
    WaitQueue *queue = link->queue;

    if (queue == NULL) {
        return false;
    }

    if (link->prev != NULL) {
        link->prev->wait.link.next = link->next;
    } else {
        queue->head = link->next;
    }

    if (link->next != NULL) {
        link->next->wait.link.prev = link->prev;
    } else {
        queue->tail = link->prev;
    }

    link->queue = NULL;
    link->next = NULL;
    link->prev = NULL;
    queue->count--;

    return true;
}

Thread *wait_queue_pop(WaitQueue *queue)
{
    Thread *thread = queue->head;

    if (thread != NULL) {
        wait_queue_leave(thread);
    }

    return thread;
}

WaitQueue *wait_queue_of(const Thread *thread)
{
    return thread->wait.link.queue;
}

size_t wait_queue_count(const WaitQueue *queue)
{
    return queue->count;
}
