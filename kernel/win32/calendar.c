/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "calendar.h"

#define CALENDAR_FIRST_YEAR 1601U
#define CALENDAR_LAST_YEAR 30827U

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
