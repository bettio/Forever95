/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: the names below are sDDF's timer client, so that sDDF's
 * code builds against them unchanged.
 */

#ifndef _SDDF_TIMER_CLIENT_H_
#define _SDDF_TIMER_CLIENT_H_

/*
 * sDDF's timer client (ADR-694). In sDDF the channel leads to a timer's
 * driver; here the kernel keeps the time, and the channel is one of the
 * component's own that its start list leaves unused.
 */

#include <stdint.h>

/*
 * notified(channel) once, @p timeout nanoseconds from now: never early, and
 * at most two of the kernel's ticks of 10 ms late. A component has one
 * timeout: another takes its place.
 */
void sddf_timer_set_timeout(unsigned int channel, uint64_t timeout);

/* Nanoseconds since the machine started. */
uint64_t sddf_timer_time_now(unsigned int channel);

#endif /* _SDDF_TIMER_CLIENT_H_ */
