/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CALENDAR_H_
#define _CALENDAR_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The Gregorian calendar as SYSTEMTIME uses it: months from 1, days from 1,
 * and weekdays from 0 for Sunday. Pure, so the host tests it.
 */

/**
 * @brief Whether a year has a February 29
 */
bool calendar_is_leap(uint32_t year);

/**
 * @brief The days in a month, or 0 for a month that is not 1 to 12
 */
uint32_t calendar_days_in_month(uint32_t year, uint32_t month);

/**
 * @brief Whether a date exists, for SYSTEMTIME's years 1601 to 30827
 */
bool calendar_valid(uint32_t year, uint32_t month, uint32_t day);

/**
 * @brief The day of the week of a valid date, 0 for Sunday to 6 for Saturday
 */
uint32_t calendar_weekday(uint32_t year, uint32_t month, uint32_t day);

#ifdef __cplusplus
}
#endif

#endif /* _CALENDAR_H_ */
