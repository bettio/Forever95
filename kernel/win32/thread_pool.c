/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "thread_pool.h"

#include "libk.h"

void thread_pool_init(ThreadPool *pool)
{
    memset(pool, 0, sizeof(*pool));
}

/* Zero is never a TID, so a field that was never set cannot match one. */
static uint32_t next_tid(ThreadPool *pool)
{
    pool->last_tid++;
    if (pool->last_tid == 0) {
        pool->last_tid++;
    }

    return pool->last_tid;
}

thread_pool_error_t thread_pool_alloc(ThreadPool *pool, Win32Process *process, Thread **thread_out)
{
    if (thread_pool_count(pool, process) >= THREADS_PER_PROCESS) {
        return ThreadPoolProcessFull;
    }

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        Thread *thread = &pool->threads[i];

        if (thread->state != ThreadFree) {
            continue;
        }

        memset(thread, 0, sizeof(*thread));
        thread->tid = next_tid(pool);
        thread->state = ThreadNew;
        thread->process = process;
        *thread_out = thread;

        return ThreadPoolOk;
    }

    return ThreadPoolFull;
}

void thread_pool_free(ThreadPool *pool, Thread *thread)
{
    (void) pool;

    memset(thread, 0, sizeof(*thread));
    thread->state = ThreadFree;
}

uint32_t thread_pool_slot(const ThreadPool *pool, const Thread *thread)
{
    return (uint32_t) (thread - pool->threads);
}

Thread *thread_pool_find(ThreadPool *pool, uint32_t tid)
{
    if (tid == 0) {
        return NULL;
    }

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        if (pool->threads[i].state != ThreadFree && pool->threads[i].tid == tid) {
            return &pool->threads[i];
        }
    }

    return NULL;
}

size_t thread_pool_count(const ThreadPool *pool, const Win32Process *process)
{
    size_t count = 0;

    for (size_t i = 0; i < THREAD_POOL_SIZE; i++) {
        if (pool->threads[i].state != ThreadFree && pool->threads[i].process == process) {
            count++;
        }
    }

    return count;
}
