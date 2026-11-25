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
