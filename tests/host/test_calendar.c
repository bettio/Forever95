/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The calendar the time calls use: leap years, month lengths, which dates
 * exist, and weekdays, against dates whose weekday is known. 1995-08-24 is
 * the Thursday Q25NLS formats.
 */

#include "host_test.h"

#include "calendar.h"

typedef struct
{
    uint32_t year;
    uint32_t month;
    uint32_t day;
    uint32_t weekday;
} KnownDay;

void test_calendar(void)
{
    static const KnownDay known[] = {
        {1601, 1, 1, 1},  {1900, 3, 1, 4},   {1970, 1, 1, 4},   {1995, 8, 24, 4},
        {2000, 2, 29, 2}, {2000, 3, 1, 3},   {2026, 10, 31, 6}, {2100, 2, 28, 0},
        {2100, 3, 1, 1},  {1999, 12, 31, 5}, {2024, 1, 1, 1},   {30827, 12, 31, 5},
    };

    host_expect("1996 is a leap year", calendar_is_leap(1996));
    host_expect("2000 is a leap year", calendar_is_leap(2000));
    host_expect("1900 is not", !calendar_is_leap(1900));
    host_expect("2100 is not", !calendar_is_leap(2100));
    host_expect("1995 is not", !calendar_is_leap(1995));

    host_expect_u32("January", calendar_days_in_month(1995, 1), 31);
    host_expect_u32("February 1995", calendar_days_in_month(1995, 2), 28);
    host_expect_u32("February 2000", calendar_days_in_month(2000, 2), 29);
    host_expect_u32("April", calendar_days_in_month(1995, 4), 30);
    host_expect_u32("December", calendar_days_in_month(1995, 12), 31);
    host_expect_u32("month 0", calendar_days_in_month(1995, 0), 0);
    host_expect_u32("month 13", calendar_days_in_month(1995, 13), 0);

    host_expect("1995-08-24 exists", calendar_valid(1995, 8, 24));
    host_expect("February 31 does not", !calendar_valid(1995, 2, 31));
    host_expect("February 29 1995 does not", !calendar_valid(1995, 2, 29));
    host_expect("February 29 1996 does", calendar_valid(1996, 2, 29));
    host_expect("day 0 does not", !calendar_valid(1995, 8, 0));
    host_expect("month 13 does not", !calendar_valid(1995, 13, 1));
    host_expect("1600 is before SYSTEMTIME", !calendar_valid(1600, 12, 31));
    host_expect("30828 is after it", !calendar_valid(30828, 1, 1));

    for (uint32_t index = 0; index < sizeof(known) / sizeof(known[0]); index++) {
        host_expect_u32("weekday",
                        calendar_weekday(known[index].year, known[index].month, known[index].day),
                        known[index].weekday);
    }
}
