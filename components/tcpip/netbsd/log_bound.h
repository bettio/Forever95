/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LOG_BOUND_H_
#define _LOG_BOUND_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * How much NetBSD's kernel may say. It has a line for many a frame that is
 * not as it should be, and another machine can send those as fast as the
 * network goes: they would push everything else out of the log, and hold this
 * machine up at its serial port.
 */

#include <stdbool.h>
#include <stdint.h>

/* So many lines may come at once, and one more each time so long has passed. */
#define LOG_BOUND_LINES 20U
#define LOG_BOUND_AGAIN_NS 5000000000ULL

/* All 0 at first. */
typedef struct
{
    /* How many lines of those that may come at once have been used, and since when. */
    uint32_t used;
    uint64_t since;
    uint32_t left_out;
} LogBound;

/**
 * @brief Whether one more line may be written
 *
 * @param now By a clock that never goes back, in nanoseconds
 * @param[out] left_out How many were not since the last one that was, to be said with this one
 */
bool log_bound_allows(LogBound *bound, uint64_t now, uint32_t *left_out);

#ifdef __cplusplus
}
#endif

#endif /* _LOG_BOUND_H_ */
