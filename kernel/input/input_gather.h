/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_GATHER_H_
#define _INPUT_GATHER_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>

#include "input_event.h"

/*
 * Moves that were waiting together are one movement (ADR-631). How far a
 * movement takes the pointer goes by the counts in one report, and a mouse
 * told how many reports a second to send adds up what lies between two.
 * QEMU's mouse does not: it sends each movement of the host's as a report of
 * its own, several at a time, and a quick one in small pieces would go no
 * further than a slow one. Reports read one after another, with nothing to
 * wait for between them, are added up here instead.
 */
typedef struct
{
    InputEvent move;
    bool waiting;
} InputGather;

/* The move that waited, and the event that ended the wait. */
#define INPUT_GATHER_EVENTS_MAX 2U

/**
 * @brief Start with nothing waiting
 */
void input_gather_init(InputGather *gather);

/**
 * @brief Take the next event
 *
 * A relative move joins the one that waits, or waits for the next; anything
 * else sends that one on ahead of itself. The stamp is the last report's.
 *
 * @param out Room for INPUT_GATHER_EVENTS_MAX events
 * @return How many events are ready to be passed on, in order
 */
size_t input_gather_take(InputGather *gather, const InputEvent *event,
                         InputEvent out[INPUT_GATHER_EVENTS_MAX]);

/**
 * @brief Nothing more is waiting to be read: the move that waits is whole
 *
 * @return Whether there was one, in @p out
 */
bool input_gather_end(InputGather *gather, InputEvent *out);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_GATHER_H_ */
