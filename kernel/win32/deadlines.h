/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DEADLINES_H_
#define _DEADLINES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The earliest deadline any timed wait has, so that the timer's top half can
 * tell in one comparison whether one is due, and the waits are looked through
 * only then (ADR-351). It may be earlier than every wait left, when the wait
 * that had it ended first: the next look finds nothing due and makes it exact
 * again. Deadlines are tick counts and compare as a difference, so one count
 * wrapping before another still orders them.
 */
typedef struct
{
    bool armed;
    uint32_t earliest;
} Deadlines;

/**
 * @brief Fold a wait's deadline in
 *
 * @param deadlines The record
 * @param deadline The tick count at which the wait ends
 */
void deadlines_note(Deadlines *deadlines, uint32_t deadline);

/**
 * @brief Whether the earliest deadline has come
 *
 * @param deadlines The record
 * @param now The tick count now
 */
bool deadlines_due(const Deadlines *deadlines, uint32_t now);

/**
 * @brief Forget every deadline, before the waits left note theirs again
 */
void deadlines_clear(Deadlines *deadlines);

#ifdef __cplusplus
}
#endif

#endif /* _DEADLINES_H_ */
