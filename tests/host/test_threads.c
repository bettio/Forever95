/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "thread_pool.h"

/* Stand-ins for two processes; a thread only compares the pointers. */
static int first_object;
static int second_object;
static int third_object;

#define FIRST ((Win32Process *) (void *) &first_object)
#define SECOND ((Win32Process *) (void *) &second_object)
#define THIRD ((Win32Process *) (void *) &third_object)

static ThreadPool pool;

static void test_alloc_and_free(void)
{
    Thread *thread = NULL;

    thread_pool_init(&pool);

    host_expect("allocated", thread_pool_alloc(&pool, FIRST, &thread) == ThreadPoolOk);
    host_expect("new, not yet running", thread->state == ThreadNew);
    host_expect("owned by its process", thread->process == FIRST);
    host_expect("a TID is never zero", thread->tid != 0);
    host_expect_u32("the first slot", thread_pool_slot(&pool, thread), 0);
    host_expect("found by its TID", thread_pool_find(&pool, thread->tid) == thread);
    host_expect("zero finds nothing", thread_pool_find(&pool, 0) == NULL);
    host_expect_u32("counted", (uint32_t) thread_pool_count(&pool, FIRST), 1);
    host_expect_u32("not for another process", (uint32_t) thread_pool_count(&pool, SECOND), 0);

    uint32_t tid = thread->tid;
    thread_pool_free(&pool, thread);

    host_expect("free again", thread->state == ThreadFree && thread->process == NULL);
    host_expect("its TID finds nothing", thread_pool_find(&pool, tid) == NULL);
    host_expect_u32("no longer counted", (uint32_t) thread_pool_count(&pool, FIRST), 0);
}

/* The slot comes back; the TID must not, or a stale one would name the new thread. */
static void test_reuse_gets_new_tid(void)
{
    Thread *thread = NULL;
    Thread *again = NULL;

    thread_pool_init(&pool);

    thread_pool_alloc(&pool, FIRST, &thread);
    uint32_t tid = thread->tid;
    thread_pool_free(&pool, thread);

    host_expect("allocated again", thread_pool_alloc(&pool, FIRST, &again) == ThreadPoolOk);
    host_expect("the same slot", again == thread);
    host_expect("a different TID", again->tid != tid);
    host_expect("the old TID finds nothing", thread_pool_find(&pool, tid) == NULL);
}

static void test_limits(void)
{
    Thread *thread = NULL;
    uint32_t tids[THREAD_POOL_SIZE];

    thread_pool_init(&pool);

    bool first_filled = true;
    for (uint32_t i = 0; i < THREADS_PER_PROCESS; i++) {
        first_filled = first_filled && thread_pool_alloc(&pool, FIRST, &thread) == ThreadPoolOk;
        tids[i] = thread->tid;
    }
    host_expect("32 threads for one process", first_filled);
    host_expect("the 33rd is refused",
                thread_pool_alloc(&pool, FIRST, &thread) == ThreadPoolProcessFull);

    bool second_filled = true;
    for (uint32_t i = THREADS_PER_PROCESS; i < THREAD_POOL_SIZE; i++) {
        second_filled = second_filled && thread_pool_alloc(&pool, SECOND, &thread) == ThreadPoolOk;
        tids[i] = thread->tid;
    }
    host_expect("another 32 for a second", second_filled);
    host_expect("a full pool refuses a third process",
                thread_pool_alloc(&pool, THIRD, &thread) == ThreadPoolFull);

    bool distinct = true;
    for (uint32_t i = 0; i < THREAD_POOL_SIZE; i++) {
        for (uint32_t j = i + 1; j < THREAD_POOL_SIZE; j++) {
            distinct = distinct && tids[i] != tids[j];
        }
    }
    host_expect("every TID distinct", distinct);

    thread_pool_free(&pool, &pool.threads[40]);
    host_expect("a freed slot is taken by the next thread",
                thread_pool_alloc(&pool, THIRD, &thread) == ThreadPoolOk &&
                    thread == &pool.threads[40] && thread->process == THIRD);
}

/* Zero is skipped when the counter wraps, rather than ever being issued. */
static void test_tid_wrap(void)
{
    Thread *thread = NULL;

    thread_pool_init(&pool);
    pool.last_tid = 0xFFFFFFFFU;

    thread_pool_alloc(&pool, FIRST, &thread);
    host_expect_u32("past the top comes 1", thread->tid, 1);
}

void test_threads(void)
{
    test_alloc_and_free();
    test_reuse_gets_new_tid();
    test_limits();
    test_tid_wrap();
}
