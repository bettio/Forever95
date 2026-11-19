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
 * @return false for a count with its top bit set, which names no moment
 */
bool calendar_from_filetime(uint64_t filetime, CalendarTime *time_out);

/**
 * @brief The moment Windows 95's FileTimeToSystemTime reads in a count
 *
 * A count with its top bit clear names calendar_from_filetime's moment. One
 * with it set is read as a negative count (Q55FILE huge: 2^63 reads
 * 0650-05-10 1190:14:41.819, a Tuesday): its milliseconds and its days are
 * divided toward zero, and the days and the milliseconds left over are then
 * taken as unsigned 32-bit counts, so the hour passes 23 and the year 65535,
 * of which a SYSTEMTIME keeps the low 16 bits. PROVISIONAL past that one
 * count.
 */
void calendar_from_signed_filetime(uint64_t filetime, CalendarTime *time_out);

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

/**
 * @brief The FILETIME Windows 95's DosDateTimeToFileTime makes of a FAT date
 *        and time, whatever their fields hold
 *
 * Nothing is refused (Q75FIO2 dos): a field out of range carries into the
 * next, so month 0 counts as January and 13 as the next January, day 0 is the
 * last day of the month before, and minute 60, hour 24 and second units 30
 * roll on. The moment is counted in seconds from 1970 in 32 bits, every
 * fourth year a leap year, which is why 2107-12-31 23:59:58 comes back as
 * 1971-11-25 17:31:42: the count wraps, a day late for 2100's February 29.
 * PROVISIONAL: months 14 and 15, and a date of 0 with a time.
 *
 * @return The count, 0 for a date and a time of 0
 */
uint64_t calendar_dos_to_filetime_carried(uint16_t date, uint16_t time);

/**
 * @brief The FAT stamp, the date above the time, of the even second after a
 *        stamp's
 *
 * What a file made gets as its write time (Q76STAMP now: files made between
 * x.1 and x.9 s were stamped x+2 for an even x and x+1 for an odd one, as
 * ADR-198's 13.10 s was 14). FAT's last moment, 2107-12-31 23:59:58, stays
 * itself.
 */
uint32_t calendar_dos_after(uint32_t stamp);

/**
 * @brief The stamp Windows 95's FileTimeToDosDateTime gives a FILETIME
 *
 * The time is the even second at or before the moment's, with hundredths
 * past it. A moment in 2107 stamps a date and a time of 0 (Q55FILE dos
 * y2107, 2107-12-31 23:59:58; PROVISIONAL for the rest of 2107).
 *
 * @return false for a moment before 1980 (Q55FILE dos y1970, y1979), or a
 *         count with its top bit set (PROVISIONAL)
 */
bool calendar_filetime_to_dos(uint64_t filetime, CalendarDosStamp *stamp_out);

#ifdef __cplusplus
}
#endif

#endif /* _CALENDAR_H_ */
