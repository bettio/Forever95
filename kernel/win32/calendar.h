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

/*
 * A moment as SYSTEMTIME holds it, without the Windows types, so the host
 * builds it too.
 */
typedef struct CalendarTime
{
    uint32_t year;
    uint32_t month;
    uint32_t day_of_week;
    uint32_t day;
    uint32_t hour;
    uint32_t minute;
    uint32_t second;
    uint32_t milliseconds;
} CalendarTime;

/**
 * @brief A moment as FILETIME counts it: 100-nanosecond steps since
 * 1601-01-01 00:00
 *
 * The weekday is not read.
 *
 * @return false for a date that does not exist or a time past 23:59:59.999
 */
bool calendar_to_filetime(const CalendarTime *time, uint64_t *filetime_out);

/**
 * @brief The moment a FILETIME names, with its weekday
 *
 * @return false for a count with its top bit set, as Windows refuses it
 */
bool calendar_from_filetime(uint64_t filetime, CalendarTime *time_out);

/*
 * A moment as FAT stamps it: the date and the time to the even second, as DOS
 * packs them, and the hundredths of a second past that time, as a creation
 * time's tenth byte holds them (0 to 199).
 */
typedef struct
{
    uint16_t date;
    uint16_t time;
    uint32_t hundredths;
} CalendarDosStamp;

/**
 * @brief A moment as FAT stamps it
 *
 * The weekday is not read.
 *
 * @return false for a moment that does not exist, or one FAT cannot hold:
 *         before 1980 or after 2107
 */
bool calendar_to_dos(const CalendarTime *time, CalendarDosStamp *stamp_out);

/**
 * @brief The moment a FAT stamp holds, with its weekday
 *
 * @return false for a stamp that names no moment: a month, day, hour, minute
 *         or second that does not exist, or hundredths past 199
 */
bool calendar_from_dos(const CalendarDosStamp *stamp, CalendarTime *time_out);

#ifdef __cplusplus
}
#endif

#endif /* _CALENDAR_H_ */
