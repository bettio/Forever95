/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "calendar.h"

#define CALENDAR_FIRST_YEAR 1601U
#define CALENDAR_LAST_YEAR 30827U

/* The years a DOS date can hold: seven bits counted from 1980. */
#define CALENDAR_DOS_FIRST_YEAR 1980U
#define CALENDAR_DOS_LAST_YEAR 2107U

bool calendar_is_leap(uint32_t year)
{
    return (year % 4U == 0 && year % 100U != 0) || year % 400U == 0;
}

uint32_t calendar_days_in_month(uint32_t year, uint32_t month)
{
    static const uint8_t days[12] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};

    if (month < 1 || month > 12) {
        return 0;
    }

    return days[month - 1] + (month == 2 && calendar_is_leap(year) ? 1U : 0U);
}

bool calendar_valid(uint32_t year, uint32_t month, uint32_t day)
{
    return year >= CALENDAR_FIRST_YEAR && year <= CALENDAR_LAST_YEAR && day >= 1 &&
           day <= calendar_days_in_month(year, month);
}

/*
 * Sakamoto's method: the month offsets make March the first month of a
 * shifted year, so February 29 falls at the end where it moves nothing.
 */
uint32_t calendar_weekday(uint32_t year, uint32_t month, uint32_t day)
{
    static const uint8_t offsets[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    uint32_t shifted = month < 3 ? year - 1 : year;

    return (shifted + shifted / 4U - shifted / 100U + shifted / 400U + offsets[month - 1] + day) %
           7U;
}

#define TICKS_PER_MILLISECOND 10000U
#define MILLISECONDS_PER_DAY 86400000U
#define DAYS_PER_400_YEARS 146097U

static uint32_t days_in_year(uint32_t year)
{
    return calendar_is_leap(year) ? 366U : 365U;
}

/* Long division one bit at a time: the kernel links no 64-bit division. */
static uint64_t divide(uint64_t value, uint32_t divisor, uint32_t *remainder_out)
{
    uint64_t quotient = 0;
    uint64_t remainder = 0;

    for (int bit = 63; bit >= 0; bit--) {
        remainder = (remainder << 1) | ((value >> bit) & 1U);
        if (remainder >= divisor) {
            remainder -= divisor;
            quotient |= (uint64_t) 1 << bit;
        }
    }
    *remainder_out = (uint32_t) remainder;

    return quotient;
}

bool calendar_to_filetime(const CalendarTime *time, uint64_t *filetime_out)
{
    if (!calendar_valid(time->year, time->month, time->day) || time->hour > 23 ||
        time->minute > 59 || time->second > 59 || time->milliseconds > 999) {
        return false;
    }

    uint32_t years = time->year - CALENDAR_FIRST_YEAR;
    uint32_t days = (years / 400U) * DAYS_PER_400_YEARS;

    for (uint32_t year = time->year - years % 400U; year < time->year; year++) {
        days += days_in_year(year);
    }
    for (uint32_t month = 1; month < time->month; month++) {
        days += calendar_days_in_month(time->year, month);
    }
    days += time->day - 1;

    uint32_t milliseconds =
        ((time->hour * 60U + time->minute) * 60U + time->second) * 1000U + time->milliseconds;

    *filetime_out = ((uint64_t) days * MILLISECONDS_PER_DAY + milliseconds) * TICKS_PER_MILLISECOND;

    return true;
}

/*
 * The moment a count of days from 1601-01-01 and the milliseconds into that day name. The weekday
 * comes from the count, 1601-01-01 being a Monday, so that a count past the calendar's years
 * still has one.
 */
static void moment_from_days(uint32_t days, uint32_t milliseconds, CalendarTime *time_out)
{
    uint32_t weekday = (days % 7U + 1U) % 7U;
    uint32_t year = CALENDAR_FIRST_YEAR + (days / DAYS_PER_400_YEARS) * 400U;

    days %= DAYS_PER_400_YEARS;
    while (days >= days_in_year(year)) {
        days -= days_in_year(year);
        year++;
    }

    uint32_t month = 1;

    while (days >= calendar_days_in_month(year, month)) {
        days -= calendar_days_in_month(year, month);
        month++;
    }

    time_out->year = year;
    time_out->month = month;
    time_out->day = days + 1;
    time_out->day_of_week = weekday;
    time_out->hour = milliseconds / 3600000U;
    time_out->minute = milliseconds / 60000U % 60U;
    time_out->second = milliseconds / 1000U % 60U;
    time_out->milliseconds = milliseconds % 1000U;
}

bool calendar_from_filetime(uint64_t filetime, CalendarTime *time_out)
{
    uint32_t ticks;
    uint32_t milliseconds;

    if ((filetime >> 63) != 0) {
        return false;
    }

    uint64_t whole = divide(filetime, TICKS_PER_MILLISECOND, &ticks);
    uint32_t days = (uint32_t) divide(whole, MILLISECONDS_PER_DAY, &milliseconds);

    (void) ticks;
    moment_from_days(days, milliseconds, time_out);

    return true;
}

void calendar_from_signed_filetime(uint64_t filetime, CalendarTime *time_out)
{
    uint32_t ticks;
    uint32_t milliseconds;

    if ((filetime >> 63) == 0) {
        (void) calendar_from_filetime(filetime, time_out);
        return;
    }

    /* Divided as magnitudes, so toward zero; then negated in 32 bits. */
    uint64_t whole = divide((uint64_t) 0 - filetime, TICKS_PER_MILLISECOND, &ticks);
    uint32_t days = (uint32_t) divide(whole, MILLISECONDS_PER_DAY, &milliseconds);

    (void) ticks;
    moment_from_days(0U - days, 0U - milliseconds, time_out);
}

bool calendar_filetime_to_dos(uint64_t filetime, CalendarDosStamp *stamp_out)
{
    CalendarTime moment;

    if (!calendar_from_filetime(filetime, &moment) || moment.year < CALENDAR_DOS_FIRST_YEAR) {
        return false;
    }
    if (moment.year >= CALENDAR_DOS_LAST_YEAR) {
        stamp_out->date = 0;
        stamp_out->time = 0;
        stamp_out->hundredths = 0;
        return true;
    }

    return calendar_to_dos(&moment, stamp_out);
}

bool calendar_to_dos(const CalendarTime *time, CalendarDosStamp *stamp_out)
{
    if (!calendar_valid(time->year, time->month, time->day) ||
        time->year < CALENDAR_DOS_FIRST_YEAR || time->year > CALENDAR_DOS_LAST_YEAR ||
        time->hour > 23 || time->minute > 59 || time->second > 59 || time->milliseconds > 999) {
        return false;
    }

    stamp_out->date =
        (uint16_t) (((time->year - CALENDAR_DOS_FIRST_YEAR) << 9) | (time->month << 5) | time->day);
    stamp_out->time = (uint16_t) ((time->hour << 11) | (time->minute << 5) | (time->second / 2U));
    stamp_out->hundredths = (time->second % 2U) * 100U + time->milliseconds / 10U;

    return true;
}

/* The days from 1601-01-01 to 1970-01-01, where the 32-bit count of seconds starts. */
#define DAYS_TO_1970 134774U

uint64_t calendar_dos_to_filetime_carried(uint16_t date, uint16_t time)
{
    /* The days before each month of a year with no February 29; month 0 counts as January. */
    static const uint16_t before_month[16] = {0,   0,   31,  59,  90,  120, 151, 181,
                                              212, 243, 273, 304, 334, 365, 396, 424};

    if (date == 0 && time == 0) {
        return 0;
    }

    uint32_t year = CALENDAR_DOS_FIRST_YEAR + (date >> 9);
    uint32_t month = (date >> 5) & 0x0FU;
    /* Day 0 subtracts one: unsigned arithmetic wraps, and the seconds wrap anyway. */
    uint32_t days =
        (year - 1970U) * 365U + (year - 1969U) / 4U + before_month[month] + (date & 0x1FU) - 1U;

    if (month > 2 && year % 4U == 0) {
        days++;
    }

    uint32_t seconds = days * 86400U + (uint32_t) (time >> 11) * 3600U +
                       ((time >> 5) & 0x3FU) * 60U + (time & 0x1FU) * 2U;

    return ((uint64_t) DAYS_TO_1970 * MILLISECONDS_PER_DAY + (uint64_t) seconds * 1000U) *
           TICKS_PER_MILLISECOND;
}

uint32_t calendar_dos_after(uint32_t stamp)
{
    uint32_t year = CALENDAR_DOS_FIRST_YEAR + (stamp >> 25);
    uint32_t month = (stamp >> 21) & 0x0FU;
    uint32_t day = (stamp >> 16) & 0x1FU;
    uint32_t hour = (stamp >> 11) & 0x1FU;
    uint32_t minute = (stamp >> 5) & 0x3FU;
    uint32_t units = (stamp & 0x1FU) + 1U;

    if (units == 30U) {
        units = 0;
        minute++;
    }
    if (minute == 60U) {
        minute = 0;
        hour++;
    }
    if (hour == 24U) {
        hour = 0;
        day++;
    }
    if (day > calendar_days_in_month(year, month)) {
        day = 1;
        month++;
    }
    if (month == 13U) {
        month = 1;
        year++;
    }
    if (year > CALENDAR_DOS_LAST_YEAR) {
        return stamp;
    }

    return (((year - CALENDAR_DOS_FIRST_YEAR) << 9 | month << 5 | day) << 16) | hour << 11 |
           minute << 5 | units;
}

bool calendar_from_dos(const CalendarDosStamp *stamp, CalendarTime *time_out)
{
    uint32_t year = CALENDAR_DOS_FIRST_YEAR + (stamp->date >> 9);
    uint32_t month = (stamp->date >> 5) & 0x0FU;
    uint32_t day = stamp->date & 0x1FU;
    uint32_t hour = stamp->time >> 11;
    uint32_t minute = (stamp->time >> 5) & 0x3FU;
    uint32_t second = (stamp->time & 0x1FU) * 2U;

    if (!calendar_valid(year, month, day) || hour > 23 || minute > 59 || second > 58 ||
        stamp->hundredths > 199) {
        return false;
    }

    time_out->year = year;
    time_out->month = month;
    time_out->day = day;
    time_out->day_of_week = calendar_weekday(year, month, day);
    time_out->hour = hour;
    time_out->minute = minute;
    time_out->second = second + stamp->hundredths / 100U;
    time_out->milliseconds = (stamp->hundredths % 100U) * 10U;

    return true;
}
