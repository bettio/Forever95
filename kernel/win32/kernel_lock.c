/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel_lock.h"

#include "libk.h"

void kernel_lock_init(KernelLock *lock)
{
    memset(lock, 0, sizeof(*lock));
}

bool kernel_lock_take(KernelLock *lock, Thread *thread)
{
    if (lock->owner != NULL) {
        return false;
    }

    lock->owner = thread;

    return true;
}

bool kernel_lock_wait(KernelLock *lock, Thread *thread)
{
    if (lock->owner == thread) {
        return false;
    }

    return run_queue_push(&lock->waiters, thread);
}

Thread *kernel_lock_give(KernelLock *lock)
{
    lock->owner = run_queue_pop(&lock->waiters);

    return lock->owner;
}

bool kernel_lock_drop(KernelLock *lock, const Thread *thread)
{
    return run_queue_remove(&lock->waiters, thread);
}

Thread *kernel_lock_owner(const KernelLock *lock)
{
    return lock->owner;
}

size_t kernel_lock_waiting(const KernelLock *lock)
{
    return run_queue_count(&lock->waiters);
}
