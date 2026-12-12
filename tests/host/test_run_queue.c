/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "run_queue.h"

static RunQueue queue;

/* Only their addresses matter to the queue. */
static Thread threads[RUN_QUEUE_CAPACITY + 1];

static void test_fifo(void)
{
    run_queue_init(&queue);

    host_expect("an empty pop gives nothing", run_queue_pop(&queue) == NULL);

    host_expect("first queued", run_queue_push(&queue, &threads[0]));
    host_expect("second queued", run_queue_push(&queue, &threads[1]));
    host_expect("third queued", run_queue_push(&queue, &threads[2]));
    host_expect_u32("three counted", (uint32_t) run_queue_count(&queue), 3);

    host_expect("the first out is the first in", run_queue_pop(&queue) == &threads[0]);
    host_expect("then the second", run_queue_pop(&queue) == &threads[1]);

    /* A yield: the running thread goes to the back of what is left. */
    host_expect("queued again behind the rest", run_queue_push(&queue, &threads[0]));
    host_expect("the third before it", run_queue_pop(&queue) == &threads[2]);
    host_expect("then the requeued one", run_queue_pop(&queue) == &threads[0]);
    host_expect("empty again", run_queue_pop(&queue) == NULL);
    host_expect_u32("nothing counted", (uint32_t) run_queue_count(&queue), 0);
}

static void test_duplicate(void)
{
    run_queue_init(&queue);

    run_queue_push(&queue, &threads[0]);
    run_queue_push(&queue, &threads[1]);

    host_expect("a queued thread is refused", !run_queue_push(&queue, &threads[0]));
    host_expect_u32("still two", (uint32_t) run_queue_count(&queue), 2);
    host_expect("contains the first", run_queue_contains(&queue, &threads[0]));
    host_expect("not a third", !run_queue_contains(&queue, &threads[2]));
}

static void test_remove(void)
{
    run_queue_init(&queue);

    for (uint32_t i = 0; i < 4; i++) {
        run_queue_push(&queue, &threads[i]);
    }

    host_expect("removed from the middle", run_queue_remove(&queue, &threads[1]));
    host_expect("not queued any more", !run_queue_contains(&queue, &threads[1]));
    host_expect("not removed twice", !run_queue_remove(&queue, &threads[1]));
    host_expect_u32("three left", (uint32_t) run_queue_count(&queue), 3);
    host_expect("the order kept: 0", run_queue_pop(&queue) == &threads[0]);
    host_expect("the order kept: 2", run_queue_pop(&queue) == &threads[2]);
    host_expect("the order kept: 3", run_queue_pop(&queue) == &threads[3]);
    host_expect("then nothing", run_queue_pop(&queue) == NULL);
}

/* Every thread of the pool at once, starting part way round the ring. */
static void test_full_and_wrapped(void)
{
    run_queue_init(&queue);

    for (uint32_t i = 0; i < 5; i++) {
        run_queue_push(&queue, &threads[i]);
        run_queue_pop(&queue);
    }

    bool filled = true;
    for (uint32_t i = 0; i < RUN_QUEUE_CAPACITY; i++) {
        filled = run_queue_push(&queue, &threads[i]) && filled;
    }
    host_expect("the whole pool queued", filled);
    host_expect("one more is refused", !run_queue_push(&queue, &threads[RUN_QUEUE_CAPACITY]));

    host_expect("removed across the wrap",
                run_queue_remove(&queue, &threads[RUN_QUEUE_CAPACITY - 3]));

    bool in_order = true;
    for (uint32_t i = 0; i < RUN_QUEUE_CAPACITY; i++) {
        if (i == RUN_QUEUE_CAPACITY - 3) {
            continue;
        }
        in_order = run_queue_pop(&queue) == &threads[i] && in_order;
    }
    host_expect("every one out in order", in_order);
    host_expect("then nothing", run_queue_pop(&queue) == NULL);
}

/* A thread handed the kernel lock goes ahead of every other, across the ring's wrap too. */
static void test_push_front(void)
{
    run_queue_init(&queue);

    host_expect("ahead in an empty queue", run_queue_push_front(&queue, &threads[0]));
    host_expect("and out first", run_queue_pop(&queue) == &threads[0]);

    run_queue_push(&queue, &threads[1]);
    run_queue_push(&queue, &threads[2]);
    host_expect("ahead of the older ones", run_queue_push_front(&queue, &threads[3]));
    host_expect("a queued one is refused", !run_queue_push_front(&queue, &threads[1]));
    host_expect("the newest out first", run_queue_pop(&queue) == &threads[3]);
    host_expect("then the others in order",
                run_queue_pop(&queue) == &threads[1] && run_queue_pop(&queue) == &threads[2]);

    run_queue_init(&queue);
    for (uint32_t i = 0; i + 1 < RUN_QUEUE_CAPACITY; i++) {
        run_queue_push(&queue, &threads[i]);
    }
    host_expect("the last place taken at the front",
                run_queue_push_front(&queue, &threads[RUN_QUEUE_CAPACITY - 1]));
    host_expect("a full queue refuses",
                !run_queue_push_front(&queue, &threads[RUN_QUEUE_CAPACITY]));
    host_expect("the front one out first",
                run_queue_pop(&queue) == &threads[RUN_QUEUE_CAPACITY - 1]);
    host_expect("then the first queued", run_queue_pop(&queue) == &threads[0]);
}

void test_run_queue(void)
{
    test_fifo();
    test_duplicate();
    test_remove();
    test_full_and_wrapped();
    test_push_front();
}
