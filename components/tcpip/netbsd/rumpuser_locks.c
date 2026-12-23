/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright (c) 2007-2013 Antti Kantee
 * Copyright (c) 2014 Justin Cormack
 *
 * SPDX-License-Identifier: (Apache-2.0 OR LGPL-2.1-or-later) AND BSD-2-Clause
 *
 * The functions follow those of the same names in NetBSD's
 * lib/librumpuser/rumpfiber.c, the conditions' most of all. The notice of that
 * file is in third_party/netbsd-parts/LICENSE.
 *
 * STYLE EXCEPTION: the functions and types here are named, and take what they
 * take, as rump/rumpuser.h has them.
 */

/*
 * The mutexes, readers' and writers' locks and conditions that NetBSD's
 * kernel asks for (rumpuser(3)), over the fibers beside this (ADR-697). A
 * fiber gives the kernel's processor up before it waits, but where the name
 * says "nowrap": there it has none, or the mutex is one that is never held
 * by a fiber that waits for the processor.
 *
 * It reads none of NetBSD's kernel's headers, so that the tests on the host
 * can have it. Errors are the numbers of whoever compiles it, the kernel's
 * own in the kernel.
 */

#define RUMP__CURLWP_PRIVATE

#include <sys/types.h>

#include <errno.h>
#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include <rump/rumpuser.h>

#include "fibers.h"
#include "host.h"
#include "net_heap.h"
#include "netbsd_layer.h"

#define NS_PER_SECOND 1000000000ULL

struct rumpuser_mtx
{
    FiberQueue waiting;
    /* Who holds it, and by the kernel's own name, which not every fiber has. */
    const Fiber *holder;
    struct lwp *owner;
    int flags;
};

/* The kernel has no answer for a lock that could not be made, and neither has librumpuser. */
static void *take(uint32_t size)
{
    void *memory = net_heap_take(size, 0);

    if (memory == NULL) {
        host_end("no memory for a lock of the network stack's");
    }

    return memory;
}

void rumpuser_mutex_init(struct rumpuser_mtx **out, int flags)
{
    *out = take(sizeof(**out));
    **out = (struct rumpuser_mtx) {.flags = flags};
}

void rumpuser_mutex_destroy(struct rumpuser_mtx *mutex)
{
    net_heap_give(mutex);
}

int rumpuser_mutex_spin_p(struct rumpuser_mtx *mutex)
{
    return (mutex->flags & RUMPUSER_MTX_SPIN) != 0;
}

int rumpuser_mutex_tryenter(struct rumpuser_mtx *mutex)
{
    if (mutex->holder != NULL) {
        return EBUSY;
    }
    mutex->holder = fiber_current();
    mutex->owner = rumpuser_curlwp();

    return 0;
}

void rumpuser_mutex_enter_nowrap(struct rumpuser_mtx *mutex)
{
    if (mutex->holder == fiber_current()) {
        host_end("a thread of the network stack's took a lock twice");
    }
    while (rumpuser_mutex_tryenter(mutex) != 0) {
        fiber_wait(&mutex->waiting, FIBER_FOREVER);
    }
}

void rumpuser_mutex_enter(struct rumpuser_mtx *mutex)
{
    if (rumpuser_mutex_tryenter(mutex) == 0) {
        return;
    }

    int locks = netbsd_let_go(NULL);

    rumpuser_mutex_enter_nowrap(mutex);
    netbsd_take_back(locks, NULL);
}

void rumpuser_mutex_exit(struct rumpuser_mtx *mutex)
{
    mutex->holder = NULL;
    mutex->owner = NULL;
    fiber_wake_one(&mutex->waiting);
}

void rumpuser_mutex_owner(struct rumpuser_mtx *mutex, struct lwp **out)
{
    *out = mutex->owner;
}

/* For many readers or one writer; a writer that waits holds up new readers. */
struct rumpuser_rw
{
    FiberQueue readers_waiting;
    FiberQueue writers_waiting;
    const Fiber *writer;
    uint32_t readers;
};

void rumpuser_rw_init(struct rumpuser_rw **out)
{
    *out = take(sizeof(**out));
    **out = (struct rumpuser_rw) {0};
}

void rumpuser_rw_destroy(struct rumpuser_rw *lock)
{
    net_heap_give(lock);
}

int rumpuser_rw_tryenter(int kind, struct rumpuser_rw *lock)
{
    if (lock->writer != NULL) {
        return EBUSY;
    }
    if (kind == RUMPUSER_RW_WRITER) {
        if (lock->readers != 0) {
            return EBUSY;
        }
        lock->writer = fiber_current();
        return 0;
    }
    if (lock->writers_waiting.first != NULL) {
        return EBUSY;
    }
    lock->readers++;

    return 0;
}

void rumpuser_rw_enter(int kind, struct rumpuser_rw *lock)
{
    if (rumpuser_rw_tryenter(kind, lock) == 0) {
        return;
    }

    FiberQueue *queue =
        kind == RUMPUSER_RW_WRITER ? &lock->writers_waiting : &lock->readers_waiting;
    int locks = netbsd_let_go(NULL);

    do {
        fiber_wait(queue, FIBER_FOREVER);
    } while (rumpuser_rw_tryenter(kind, lock) != 0);
    netbsd_take_back(locks, NULL);
}

static void wake_next(struct rumpuser_rw *lock)
{
    if (lock->readers == 0 && fiber_wake_one(&lock->writers_waiting)) {
        return;
    }
    if (lock->writers_waiting.first == NULL) {
        fiber_wake_all(&lock->readers_waiting);
    }
}

void rumpuser_rw_exit(struct rumpuser_rw *lock)
{
    if (lock->writer != NULL) {
        lock->writer = NULL;
    } else {
        lock->readers--;
    }
    wake_next(lock);
}

int rumpuser_rw_tryupgrade(struct rumpuser_rw *lock)
{
    if (lock->readers != 1U) {
        return EBUSY;
    }
    lock->readers = 0;
    lock->writer = fiber_current();

    return 0;
}

void rumpuser_rw_downgrade(struct rumpuser_rw *lock)
{
    lock->writer = NULL;
    lock->readers = 1;
    wake_next(lock);
}

/* Which of the readers this is the lock cannot say, and librumpuser's cannot either. */
void rumpuser_rw_held(int kind, struct rumpuser_rw *lock, int *out)
{
    *out = kind == RUMPUSER_RW_WRITER ? lock->writer == fiber_current() : lock->readers != 0;
}

struct rumpuser_cv
{
    FiberQueue waiting;
    /* Those that wait, or have been woken and are not back yet: the kernel counts them so. */
    uint32_t waiters;
};

void rumpuser_cv_init(struct rumpuser_cv **out)
{
    *out = take(sizeof(**out));
    **out = (struct rumpuser_cv) {0};
}

void rumpuser_cv_destroy(struct rumpuser_cv *condition)
{
    net_heap_give(condition);
}

/*
 * A spin mutex of the kernel's is taken by those who have the processor, any
 * other by those who may have given it up: so each comes back in its order,
 * or two fibers could each wait for what the other has.
 */
static bool wait_for(struct rumpuser_cv *condition, struct rumpuser_mtx *mutex, uint64_t until)
{
    const int both = RUMPUSER_MTX_KMUTEX | RUMPUSER_MTX_SPIN;
    int locks = netbsd_let_go(mutex);

    condition->waiters++;
    rumpuser_mutex_exit(mutex);

    bool timed_out = fiber_wait(&condition->waiting, until);

    if ((mutex->flags & both) == both) {
        netbsd_take_back(locks, mutex);
        rumpuser_mutex_enter_nowrap(mutex);
    } else {
        rumpuser_mutex_enter_nowrap(mutex);
        netbsd_take_back(locks, mutex);
    }
    condition->waiters--;

    return timed_out;
}

void rumpuser_cv_wait(struct rumpuser_cv *condition, struct rumpuser_mtx *mutex)
{
    wait_for(condition, mutex, FIBER_FOREVER);
}

void rumpuser_cv_wait_nowrap(struct rumpuser_cv *condition, struct rumpuser_mtx *mutex)
{
    condition->waiters++;
    rumpuser_mutex_exit(mutex);
    fiber_wait(&condition->waiting, FIBER_FOREVER);
    rumpuser_mutex_enter_nowrap(mutex);
    condition->waiters--;
}

int rumpuser_cv_timedwait(struct rumpuser_cv *condition, struct rumpuser_mtx *mutex,
                          int64_t seconds, int64_t nanoseconds)
{
    uint64_t until = host_time() + (uint64_t) seconds * NS_PER_SECOND + (uint64_t) nanoseconds;

    return wait_for(condition, mutex, until) ? ETIMEDOUT : 0;
}

void rumpuser_cv_signal(struct rumpuser_cv *condition)
{
    fiber_wake_one(&condition->waiting);
}

void rumpuser_cv_broadcast(struct rumpuser_cv *condition)
{
    fiber_wake_all(&condition->waiting);
}

void rumpuser_cv_has_waiters(struct rumpuser_cv *condition, int *out)
{
    *out = condition->waiters != 0;
}
