/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_RING_H_
#define _INPUT_RING_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "input_event.h"

/*
 * Between the drivers' top halves and whatever consumes input (ADR-080).
 * One producer pushes from interrupt context and one consumer pops with
 * interrupts off, outside any interruptible section, so neither can see the
 * other half way through and no lock is needed. It holds a test's whole
 * script, typed into a program before the program reads any of it.
 */
#define INPUT_RING_CAPACITY 256U

typedef struct
{
    uint32_t pushed;
    uint32_t popped;
    /* Events refused because the ring was full; the newest are the ones lost. */
    uint32_t dropped;
    uint32_t high_water;
} InputRingStats;

typedef struct
{
    InputEvent events[INPUT_RING_CAPACITY];
    uint32_t head;
    uint32_t len;
    InputRingStats stats;
} InputRing;

/**
 * @brief Start empty, with every count at zero
 */
void input_ring_init(InputRing *ring);

/**
 * @brief Queue an event behind every other
 *
 * A full ring keeps what it holds and counts the event as dropped: the
 * oldest input is what a consumer that fell behind still needs first, and a
 * press whose release was lost is worse than both being lost.
 *
 * @return false if the ring was full
 */
bool input_ring_push(InputRing *ring, const InputEvent *event);

/**
 * @brief Take the oldest event
 *
 * @return false if there was none
 */
bool input_ring_pop(InputRing *ring, InputEvent *out);

/**
 * @brief How many events are waiting
 */
size_t input_ring_count(const InputRing *ring);

/**
 * @brief What the ring has seen since it was made
 */
const InputRingStats *input_ring_stats(const InputRing *ring);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_RING_H_ */
