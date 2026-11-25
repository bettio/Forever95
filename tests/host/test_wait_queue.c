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

/* Only the wait blocks in each matter to the queue. */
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

static WaitQueue third;

/*
 * A thread on three queues, taken by the middle one, is on none of them
 * afterwards, knows which took it, and leaves the other waiters in order.
 */
static void test_many(void)
{
    WaitBlock blocks[3];
    WaitQueue *const queues[3] = {&queue, &other, &third};

    reset();
    wait_queue_init(&third);

    host_expect("nothing waited on by no blocks",
                !wait_queue_push_many(&threads[0], blocks, queues, 0));
    wait_queue_push(&queue, &threads[1]);
    host_expect("on three at once", wait_queue_push_many(&threads[0], blocks, queues, 3));
    wait_queue_push(&third, &threads[2]);
    host_expect("not again while waiting", !wait_queue_push(&third, &threads[0]));
    host_expect("nor many again", !wait_queue_push_many(&threads[0], blocks, queues, 3));
    host_expect_u32("the first has two", (uint32_t) wait_queue_count(&queue), 2);
    host_expect_u32("the second has one", (uint32_t) wait_queue_count(&other), 1);
    host_expect_u32("the third has two", (uint32_t) wait_queue_count(&third), 2);
    host_expect("the first queue's head is still first", wait_queue_first(&queue) == &threads[1]);

    host_expect("the middle queue gives it", wait_queue_pop(&other) == &threads[0]);
    host_expect_u32("taken by its block 1", wait_queue_taken_by(&threads[0]), 1);
    host_expect("on no queue after", wait_queue_of(&threads[0]) == NULL);
    host_expect_u32("the first keeps one", (uint32_t) wait_queue_count(&queue), 1);
    host_expect_u32("the third keeps one", (uint32_t) wait_queue_count(&third), 1);
    host_expect("the other waiter is the third's", wait_queue_pop(&third) == &threads[2]);
    host_expect("and the first's", wait_queue_pop(&queue) == &threads[1]);
    host_expect_u32("a single wait is taken by block 0", wait_queue_taken_by(&threads[1]), 0);

    /* Leaving takes it off all of them, and it may wait again. */
    wait_queue_push_many(&threads[0], blocks, queues, 3);
    host_expect("leaves", wait_queue_leave(&threads[0]));
    host_expect_u32("first empty", (uint32_t) wait_queue_count(&queue), 0);
    host_expect_u32("second empty", (uint32_t) wait_queue_count(&other), 0);
    host_expect_u32("third empty", (uint32_t) wait_queue_count(&third), 0);
    host_expect("left twice is refused", !wait_queue_leave(&threads[0]));
    host_expect("then a single wait again", wait_queue_push(&third, &threads[0]));
}

void test_wait_queue(void)
{
    test_fifo();
    test_one_queue_at_a_time();
    test_leave_keeps_order();
    test_many();
}
