/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _WALL_CLOCK_H_
#define _WALL_CLOCK_H_

#include <stdbool.h>

#include "calendar.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * The machine's date and time, one for all: the clock chip's, which keeps
 * local time as DOS and Windows 95 leave it, moved by what a program has set.
 * The chip itself keeps the time it has.
 */

/**
 * @brief This moment, to the PC's last tick, its weekday worked out from the date
 *
 * @return false for a chip that cannot be read or holds no date
 */
bool wall_clock_read(CalendarTime *time_out);

/**
 * @brief Make this moment @p time, until the machine starts again
 *
 * The date is set first and the time of day then, as Windows 95 does: with a
 * time of day that does not exist the clock is at the new date all the same.
 * Milliseconds past 999 count as 999. The weekday is not read.
 *
 * @return false for a date that does not exist or is not of 1980 to 2099, for
 *         a time of day that does not exist, or with no chip to go on from
 */
bool wall_clock_set(const CalendarTime *time);

#ifdef __cplusplus
}
#endif

#endif /* _WALL_CLOCK_H_ */
