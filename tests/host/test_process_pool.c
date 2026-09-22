/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "process_pool.h"

static ProcessPool pool;

static void test_alloc_and_free(void)
{
    uint32_t slot = 0xFFFFFFFFU;
    uint32_t found = 0xFFFFFFFFU;

    process_pool_init(&pool);

    host_expect("allocated", process_pool_alloc(&pool, &slot));
    host_expect_u32("the first slot", slot, 0);
    host_expect("loading, not yet ready", pool.slots[slot].state == ProcessSlotLoading);
    host_expect_u32("the first PID is 1", pool.slots[slot].pid, 1);
    host_expect("found by its PID", process_pool_find(&pool, 1, &found) && found == slot);
    host_expect("zero finds nothing", !process_pool_find(&pool, 0, &found));
    host_expect_u32("counted", (uint32_t) process_pool_count(&pool), 1);

    process_pool_free(&pool, slot);

    host_expect("free again", pool.slots[slot].state == ProcessSlotFree);
    host_expect("its PID finds nothing", !process_pool_find(&pool, 1, &found));
    host_expect_u32("no longer counted", (uint32_t) process_pool_count(&pool), 0);
}

/* A/B/A reuses the slot every time; the PID must still be new each time. */
static void test_reuse_gets_new_pid(void)
{
    uint32_t pids[3];
    uint32_t slot = 0;
    uint32_t found = 0;

    process_pool_init(&pool);

    bool same_slot = true;
    for (uint32_t i = 0; i < 3; i++) {
        process_pool_alloc(&pool, &slot);
        same_slot = same_slot && slot == 0;
        pids[i] = pool.slots[slot].pid;
        process_pool_free(&pool, slot);
    }

    host_expect("the same slot each time", same_slot);
    host_expect("PIDs 1, 2, 3", pids[0] == 1 && pids[1] == 2 && pids[2] == 3);
    host_expect("an old PID finds nothing", !process_pool_find(&pool, pids[0], &found));
}

static void test_limits(void)
{
    uint32_t pids[PROCESS_POOL_SIZE];
    uint32_t slot = 0;

    process_pool_init(&pool);

    bool filled = true;
    for (uint32_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        filled = filled && process_pool_alloc(&pool, &slot) && slot == i;
        pids[i] = pool.slots[slot].pid;
    }
    host_expect("16 processes", filled);
    host_expect_u32("all counted", (uint32_t) process_pool_count(&pool), PROCESS_POOL_SIZE);
    host_expect("the 17th is refused", !process_pool_alloc(&pool, &slot));

    bool distinct = true;
    for (uint32_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        for (uint32_t j = i + 1; j < PROCESS_POOL_SIZE; j++) {
            distinct = distinct && pids[i] != pids[j];
        }
    }
    host_expect("every PID distinct", distinct);

    process_pool_free(&pool, 9);
    host_expect("a freed slot is taken by the next process",
                process_pool_alloc(&pool, &slot) && slot == 9 &&
                    pool.slots[9].pid == PROCESS_POOL_SIZE + 1);
}

/* Zero is skipped when the counter wraps, rather than ever being issued. */
static void test_pid_wrap(void)
{
    uint32_t slot = 0;

    process_pool_init(&pool);
    pool.last_pid = 0xFFFFFFFFU;

    process_pool_alloc(&pool, &slot);
    host_expect_u32("past the top comes 1", pool.slots[slot].pid, 1);
}

void test_process_pool(void)
{
    test_alloc_and_free();
    test_reuse_gets_new_pid();
    test_limits();
    test_pid_wrap();
}
