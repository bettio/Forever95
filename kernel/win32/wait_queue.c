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

static bool waiting(const Thread *thread)
{
    const WaitQueueLink *link = &thread->wait.link;

    for (uint32_t i = 0; i < link->count; i++) {
        if (link->blocks[i].queue != NULL) {
            return true;
        }
    }

    return false;
}

static void link_block(WaitQueue *queue, WaitBlock *block, Thread *thread, uint32_t index)
{
    block->queue = queue;
    block->thread = thread;
    block->index = index;
    block->next = NULL;
    block->prev = queue->tail;

    if (queue->tail != NULL) {
        queue->tail->next = block;
    } else {
        queue->head = block;
    }

    queue->tail = block;
    queue->count++;
}

static void unlink_block(WaitBlock *block)
{
    WaitQueue *queue = block->queue;

    if (block->prev != NULL) {
        block->prev->next = block->next;
    } else {
        queue->head = block->next;
    }

    if (block->next != NULL) {
        block->next->prev = block->prev;
    } else {
        queue->tail = block->prev;
    }

    block->queue = NULL;
    block->next = NULL;
    block->prev = NULL;
    queue->count--;
}

bool wait_queue_push(WaitQueue *queue, Thread *thread)
{
    WaitQueueLink *link = &thread->wait.link;

    if (waiting(thread)) {
        return false;
    }

    link->blocks = &link->own;
    link->count = 1;
    link_block(queue, &link->own, thread, 0);

    return true;
}

bool wait_queue_push_many(Thread *thread, WaitBlock *blocks, WaitQueue *const *queues,
                          uint32_t count)
{
    WaitQueueLink *link = &thread->wait.link;

    if (count == 0 || waiting(thread)) {
        return false;
    }

    link->blocks = blocks;
    link->count = count;
    for (uint32_t i = 0; i < count; i++) {
        link_block(queues[i], &blocks[i], thread, i);
    }

    return true;
}

/*
 * The blocks may be on a kernel stack that is about to be used for
 * something else, so a thread on no queue points at none.
 */
bool wait_queue_leave(Thread *thread)
{
    WaitQueueLink *link = &thread->wait.link;
    bool left = false;

    for (uint32_t i = 0; i < link->count; i++) {
        if (link->blocks[i].queue != NULL) {
            unlink_block(&link->blocks[i]);
            left = true;
        }
    }

    link->blocks = NULL;
    link->count = 0;

    return left;
}

Thread *wait_queue_pop(WaitQueue *queue)
{
    WaitBlock *block = queue->head;

    if (block == NULL) {
        return NULL;
    }

    Thread *thread = block->thread;

    thread->wait.link.taken_by = block->index;
    wait_queue_leave(thread);

    return thread;
}

Thread *wait_queue_first(const WaitQueue *queue)
{
    return queue->head != NULL ? queue->head->thread : NULL;
}

WaitQueue *wait_queue_of(const Thread *thread)
{
    const WaitQueueLink *link = &thread->wait.link;

    for (uint32_t i = 0; i < link->count; i++) {
        if (link->blocks[i].queue != NULL) {
            return link->blocks[i].queue;
        }
    }

    return NULL;
}

uint32_t wait_queue_taken_by(const Thread *thread)
{
    return thread->wait.link.taken_by;
}

size_t wait_queue_count(const WaitQueue *queue)
{
    return queue->count;
}
