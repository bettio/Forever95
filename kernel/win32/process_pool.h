/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PROCESS_POOL_H_
#define _PROCESS_POOL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * As many as there are threads (THREAD_POOL_SIZE), of which each has one: a
 * slot alone costs next to nothing, and the process in it takes its memory
 * when it starts (ADR-695).
 */
#define PROCESS_POOL_SIZE 64U

typedef enum
{
    ProcessSlotFree,
    ProcessSlotLoading,
    ProcessSlotReady,
    ProcessSlotRunning,
    ProcessSlotParked,
    ProcessSlotExited
} process_slot_state_t;

/*
 * What the pool knows of a process: its PID and where it is in its life. The
 * process object itself is the process layer's, at the same slot, because it
 * holds i386 ABI structures a host build cannot lay out.
 */
typedef struct
{
    uint32_t pid;
    process_slot_state_t state;
} ProcessSlot;

typedef struct
{
    ProcessSlot slots[PROCESS_POOL_SIZE];
    uint32_t last_pid;
} ProcessPool;

/**
 * @brief Start with every slot free
 */
void process_pool_init(ProcessPool *pool);

/**
 * @brief Take a free slot for a new process
 *
 * The process is ProcessSlotLoading, with a PID no other process has had since
 * the pool was initialized, so a stale PID never names the process that
 * replaced it.
 *
 * @param pool The pool
 * @param[out] slot_out Receives the slot's index
 * @return false when every slot is in use
 */
bool process_pool_alloc(ProcessPool *pool, uint32_t *slot_out);

/**
 * @brief Give a slot back
 */
void process_pool_free(ProcessPool *pool, uint32_t slot);

/**
 * @brief The slot of the live process with a PID
 *
 * @return false if no slot in use has that PID
 */
bool process_pool_find(const ProcessPool *pool, uint32_t pid, uint32_t *slot_out);

/**
 * @brief How many slots are in use
 */
size_t process_pool_count(const ProcessPool *pool);

#ifdef __cplusplus
}
#endif

#endif /* _PROCESS_POOL_H_ */
