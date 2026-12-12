/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "kernel_lock.h"

static KernelLock kernel_lock_under_test;

/* Only their addresses matter to the lock. */
static Thread kernel_lock_threads[RUN_QUEUE_CAPACITY + 2];

static void test_kernel_lock_take(void)
{
    KernelLock *lock = &kernel_lock_under_test;

    kernel_lock_init(lock);
    host_expect("nobody holds a new lock", kernel_lock_owner(lock) == NULL);

    host_expect("taken when free", kernel_lock_take(lock, &kernel_lock_threads[0]));
    host_expect("held by its taker", kernel_lock_owner(lock) == &kernel_lock_threads[0]);
    host_expect("refused to another", !kernel_lock_take(lock, &kernel_lock_threads[1]));
    host_expect("refused to its owner too", !kernel_lock_take(lock, &kernel_lock_threads[0]));
    host_expect("the owner unchanged", kernel_lock_owner(lock) == &kernel_lock_threads[0]);

    host_expect("given up with nobody waiting", kernel_lock_give(lock) == NULL);
    host_expect("free again", kernel_lock_owner(lock) == NULL);
    host_expect("taken again", kernel_lock_take(lock, &kernel_lock_threads[1]));
}

/* The thread that has waited longest gets the lock, one at a time. */
static void test_kernel_lock_handoff(void)
{
    KernelLock *lock = &kernel_lock_under_test;

    kernel_lock_init(lock);
    kernel_lock_take(lock, &kernel_lock_threads[0]);

    host_expect("first waiter queued", kernel_lock_wait(lock, &kernel_lock_threads[1]));
    host_expect("second waiter queued", kernel_lock_wait(lock, &kernel_lock_threads[2]));
    host_expect("third waiter queued", kernel_lock_wait(lock, &kernel_lock_threads[3]));
    host_expect("a waiter queued twice is refused",
                !kernel_lock_wait(lock, &kernel_lock_threads[2]));
    host_expect("the owner cannot wait for itself",
                !kernel_lock_wait(lock, &kernel_lock_threads[0]));
    host_expect_u32("three waiting", (uint32_t) kernel_lock_waiting(lock), 3);

    host_expect("handed to the first", kernel_lock_give(lock) == &kernel_lock_threads[1]);
    host_expect("which holds it", kernel_lock_owner(lock) == &kernel_lock_threads[1]);
    host_expect("then the second", kernel_lock_give(lock) == &kernel_lock_threads[2]);
    host_expect("then the third", kernel_lock_give(lock) == &kernel_lock_threads[3]);
    host_expect("then nobody", kernel_lock_give(lock) == NULL);
    host_expect_u32("nobody waiting", (uint32_t) kernel_lock_waiting(lock), 0);
}

/* A thread stopped while it waits leaves the queue, and is never handed the lock. */
static void test_kernel_lock_drop(void)
{
    KernelLock *lock = &kernel_lock_under_test;

    kernel_lock_init(lock);
    kernel_lock_take(lock, &kernel_lock_threads[0]);
    for (uint32_t i = 1; i <= 4; i++) {
        kernel_lock_wait(lock, &kernel_lock_threads[i]);
    }

    host_expect("the head dropped", kernel_lock_drop(lock, &kernel_lock_threads[1]));
    host_expect("one in the middle dropped", kernel_lock_drop(lock, &kernel_lock_threads[3]));
    host_expect("the tail dropped", kernel_lock_drop(lock, &kernel_lock_threads[4]));
    host_expect("a thread not waiting is not dropped",
                !kernel_lock_drop(lock, &kernel_lock_threads[5]));
    host_expect("the owner is not dropped", !kernel_lock_drop(lock, &kernel_lock_threads[0]));

    host_expect("handed to the one left", kernel_lock_give(lock) == &kernel_lock_threads[2]);
    host_expect("never to a dropped one", kernel_lock_give(lock) == NULL);
}

/* Every thread can wait at once, in order across the queue's wrap. */
static void test_kernel_lock_full(void)
{
    KernelLock *lock = &kernel_lock_under_test;
    Thread *owner = &kernel_lock_threads[RUN_QUEUE_CAPACITY + 1];
    bool queued = true;
    bool in_order = true;

    kernel_lock_init(lock);
    kernel_lock_take(lock, owner);

    /* Half through first, so that the queue's head is in its middle when it fills. */
    for (uint32_t i = 0; i < RUN_QUEUE_CAPACITY / 2; i++) {
        kernel_lock_wait(lock, &kernel_lock_threads[i]);
    }
    for (uint32_t i = 0; i <= RUN_QUEUE_CAPACITY / 2; i++) {
        kernel_lock_give(lock);
    }
    host_expect("free after the first half", kernel_lock_owner(lock) == NULL);
    kernel_lock_take(lock, owner);

    for (uint32_t i = 0; i < RUN_QUEUE_CAPACITY; i++) {
        queued = kernel_lock_wait(lock, &kernel_lock_threads[i]) && queued;
    }
    host_expect("every thread queued", queued);
    host_expect("one more is refused",
                !kernel_lock_wait(lock, &kernel_lock_threads[RUN_QUEUE_CAPACITY]));

    for (uint32_t i = 0; i < RUN_QUEUE_CAPACITY; i++) {
        in_order = kernel_lock_give(lock) == &kernel_lock_threads[i] && in_order;
    }
    host_expect("each handed it in order", in_order);
    host_expect("then free", kernel_lock_give(lock) == NULL && kernel_lock_owner(lock) == NULL);
}

void test_kernel_lock(void)
{
    test_kernel_lock_take();
    test_kernel_lock_handoff();
    test_kernel_lock_drop();
    test_kernel_lock_full();
}
