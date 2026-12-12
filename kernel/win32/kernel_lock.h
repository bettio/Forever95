/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL_LOCK_H_
#define _KERNEL_LOCK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "run_queue.h"
#include "thread_pool.h"

/*
 * The kernel lock's books (ADR-350): the one thread allowed in the kernel's
 * code, and the threads waiting for it, served first come first. They decide
 * and record nothing else; the scheduler switches threads and keeps
 * interrupts off around each step. All-zero is a lock nobody holds.
 */
typedef struct
{
    Thread *owner;
    RunQueue waiters;
} KernelLock;

/**
 * @brief Make a lock nobody holds or waits for
 */
void kernel_lock_init(KernelLock *lock);

/**
 * @brief Give the lock to a thread if nobody holds it
 *
 * @return false when someone does, the lock unchanged
 */
bool kernel_lock_take(KernelLock *lock, Thread *thread);

/**
 * @brief Queue a thread behind those already waiting for the lock
 *
 * @return false when it waits already, or holds the lock
 */
bool kernel_lock_wait(KernelLock *lock, Thread *thread);

/**
 * @brief Give the lock up, to the thread that has waited longest
 *
 * @return The new owner, or NULL when nobody waited and the lock is free
 */
Thread *kernel_lock_give(KernelLock *lock);

/**
 * @brief Take a thread that is about to stop out of the lock's queue
 *
 * @return Whether it was waiting
 */
bool kernel_lock_drop(KernelLock *lock, const Thread *thread);

/**
 * @brief Who holds the lock, NULL for nobody
 */
Thread *kernel_lock_owner(const KernelLock *lock);

/**
 * @brief How many threads wait for the lock
 */
size_t kernel_lock_waiting(const KernelLock *lock);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL_LOCK_H_ */
