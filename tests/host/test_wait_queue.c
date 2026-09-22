/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "wait_queue.h"

#include "thread_pool.h"

static WaitQueue queue;
static WaitQueue other;

/* Only the wait link in each matters to the queue. */
static Thread threads[4];

static void reset(void)
{
    memset(threads, 0, sizeof(threads));
    wait_queue_init(&queue);
    wait_queue_init(&other);
}

static void test_fifo(void)
{
    reset();

    host_expect("an empty pop gives nothing", wait_queue_pop(&queue) == NULL);

    host_expect("first queued", wait_queue_push(&queue, &threads[0]));
    host_expect("second queued", wait_queue_push(&queue, &threads[1]));
    host_expect("third queued", wait_queue_push(&queue, &threads[2]));
    host_expect_u32("three counted", (uint32_t) wait_queue_count(&queue), 3);
    host_expect("the queue is recorded", wait_queue_of(&threads[1]) == &queue);

    host_expect("the first out is the first in", wait_queue_pop(&queue) == &threads[0]);
    host_expect("a popped thread is on no queue", wait_queue_of(&threads[0]) == NULL);
    host_expect("then the second", wait_queue_pop(&queue) == &threads[1]);
    host_expect("then the third", wait_queue_pop(&queue) == &threads[2]);
    host_expect("empty again", wait_queue_pop(&queue) == NULL);
    host_expect_u32("nothing counted", (uint32_t) wait_queue_count(&queue), 0);

    /* Emptied, it takes waiters again from the start. */
    host_expect("queued after emptying", wait_queue_push(&queue, &threads[3]));
    host_expect("and popped", wait_queue_pop(&queue) == &threads[3]);
}

static void test_one_queue_at_a_time(void)
{
    reset();

    host_expect("queued", wait_queue_push(&queue, &threads[0]));
    host_expect("not twice on one queue", !wait_queue_push(&queue, &threads[0]));
    host_expect("not on a second queue", !wait_queue_push(&other, &threads[0]));
    host_expect_u32("counted once", (uint32_t) wait_queue_count(&queue), 1);
    host_expect_u32("the other is empty", (uint32_t) wait_queue_count(&other), 0);

    host_expect("off its queue", wait_queue_leave(&threads[0]));
    host_expect("then free to wait elsewhere", wait_queue_push(&other, &threads[0]));
    host_expect("leaving twice is refused", wait_queue_leave(&threads[1]) == false);
}

static void test_leave_keeps_order(void)
{
    reset();

    for (size_t i = 0; i < 4; i++) {
        wait_queue_push(&queue, &threads[i]);
    }

    host_expect("the middle one leaves", wait_queue_leave(&threads[1]));
    host_expect("the last one leaves", wait_queue_leave(&threads[3]));
    host_expect_u32("two left", (uint32_t) wait_queue_count(&queue), 2);

    host_expect("the first still first", wait_queue_pop(&queue) == &threads[0]);
    host_expect("the third after it", wait_queue_pop(&queue) == &threads[2]);
    host_expect("nothing after", wait_queue_pop(&queue) == NULL);

    /* The tail was the one that left, so a new waiter must still land last. */
    wait_queue_push(&queue, &threads[0]);
    wait_queue_push(&queue, &threads[1]);
    host_expect("the head leaves", wait_queue_leave(&threads[0]));
    wait_queue_push(&queue, &threads[2]);
    host_expect("the survivor first", wait_queue_pop(&queue) == &threads[1]);
    host_expect("the newcomer last", wait_queue_pop(&queue) == &threads[2]);
}

void test_wait_queue(void)
{
    test_fifo();
    test_one_queue_at_a_time();
    test_leave_keeps_order();
}
