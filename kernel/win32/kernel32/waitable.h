/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _WAITABLE_H_
#define _WAITABLE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "shared_objects.h"
#include "wait_queue.h"

/*
 * What a handle names, seen as something to wait for (ADR-223): whether it
 * is signalled, how a wait takes it, and the queue a waiter goes on.
 */

/*
 * The wake a signal that hands its object to the waiter gives (an automatic
 * event, a mutex, a semaphore's count): the waiter has it, and must not look
 * again. Every other wake, an end or a manual event, only says "look again".
 */
#define WAITABLE_HANDED 0xFFFFFFF0U

typedef enum
{
    WaitableEvent,
    WaitableMutex,
    WaitableSemaphore,
    WaitableChange,
    WaitableProcess,
    WaitableThread,
    WaitableConsole
} waitable_kind_t;

struct Thread;

typedef struct
{
    waitable_kind_t kind;
    /* What it names, which also tells two handles to one object apart from two objects. */
    void *object;
    WaitQueue *queue;
} Waitable;

/* MAXIMUM_WAIT_OBJECTS. */
#define WAITABLE_MAX 64U

/* The handles of one wait, each seen as something to wait for. */
typedef struct
{
    Waitable waitables[WAITABLE_MAX];
    uint32_t count;
} WaitMany;

/**
 * @brief See each of a wait's handles as something to wait for
 *
 * Every handle is checked, then that no object is named twice, before any
 * state is looked at; the last error says what failed (6 or 87).
 *
 * @param handles count handles, in the kernel's memory
 * @return false when the wait cannot be made
 */
bool waitable_prepare(const uint32_t *handles, uint32_t count, WaitMany *many);

/**
 * @brief Make every call queued to the running thread, the oldest first
 *
 * What an alertable wait does before it looks at its objects, and again when
 * a call ends it (Q100SYNC apc). A call queued by one of them is made too.
 * The program runs meanwhile, so nothing read before is good after it.
 *
 * @return Whether there was one
 */
bool k32_queued_calls_run(void);

/**
 * @brief Take the lowest signalled object, or with all every one at once
 *
 * @return WAIT_OBJECT_0 + its index, WAIT_OBJECT_0 for all, or WAIT_TIMEOUT with nothing taken
 */
uint32_t waitable_try(const WaitMany *many, bool all);

/**
 * @brief Keep a wait's objects while it lasts
 *
 * An object can go away under a wait when its last handle closes, and its
 * place be another's by the time the wait looks at it again.
 */
void waitable_hold(const WaitMany *many);

/**
 * @brief Give back what waitable_hold() kept
 *
 * Also as a ThreadWait's many_release, for a thread that ends in its wait.
 *
 * @param context The WaitMany that was held
 */
void waitable_release(void *context);

/**
 * @brief Give an object to the waiter that has waited longest for it
 *
 * Waits for all are woken to look again and passed over, since a signal
 * alone cannot tell whether it completes one.
 *
 * @return The waiter that took it, or NULL when none did and the object stays signalled
 */
struct Thread *waitable_hand_off(WaitQueue *queue);

/**
 * @brief SetEvent, for an event the system sets for a program
 *
 * A manual-reset event lets every waiter go and stays set. An automatic one
 * goes to the longest waiter, or stays set for the next wait when there is
 * none: either way one wait takes the signal.
 */
void waitable_set_event(SharedEvent *event);

/**
 * @brief WaitForSingleObject on a mutex or a semaphore, as one of many
 */
uint32_t waitable_wait_one(uint32_t handle, uint32_t milliseconds);

/**
 * @brief Leave every mutex a thread owns to its next waiter, as the thread ends
 */
void k32_mutexes_abandon(uint32_t tid);

#ifdef __cplusplus
}
#endif

#endif /* _WAITABLE_H_ */
