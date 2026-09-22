/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "process_pool.h"

#include "libk.h"

void process_pool_init(ProcessPool *pool)
{
    memset(pool, 0, sizeof(*pool));
}

/* Zero is never a PID, so a field that was never set cannot match one. */
static uint32_t next_pid(ProcessPool *pool)
{
    pool->last_pid++;
    if (pool->last_pid == 0) {
        pool->last_pid++;
    }

    return pool->last_pid;
}

bool process_pool_alloc(ProcessPool *pool, uint32_t *slot_out)
{
    for (uint32_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        ProcessSlot *slot = &pool->slots[i];

        if (slot->state != ProcessSlotFree) {
            continue;
        }

        slot->pid = next_pid(pool);
        slot->state = ProcessSlotLoading;
        *slot_out = i;

        return true;
    }

    return false;
}

void process_pool_free(ProcessPool *pool, uint32_t slot)
{
    pool->slots[slot].pid = 0;
    pool->slots[slot].state = ProcessSlotFree;
}

bool process_pool_find(const ProcessPool *pool, uint32_t pid, uint32_t *slot_out)
{
    if (pid == 0) {
        return false;
    }

    for (uint32_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        if (pool->slots[i].state != ProcessSlotFree && pool->slots[i].pid == pid) {
            *slot_out = i;
            return true;
        }
    }

    return false;
}

size_t process_pool_count(const ProcessPool *pool)
{
    size_t count = 0;

    for (uint32_t i = 0; i < PROCESS_POOL_SIZE; i++) {
        if (pool->slots[i].state != ProcessSlotFree) {
            count++;
        }
    }

    return count;
}
