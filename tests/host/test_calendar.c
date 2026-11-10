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

/*
 * FILETIME counts worked out from the calendar: 1601-01-01 is 0, the Unix
 * epoch 0x019DB1DED53E8000, and two moments with milliseconds.
 */
static void test_filetime(void)
{
    static const CalendarTime epoch = {1970, 1, 0, 1, 0, 0, 0, 0};
    static const CalendarTime moment = {2026, 11, 0, 5, 12, 34, 56, 789};
    static const CalendarTime leap = {2000, 2, 0, 29, 23, 59, 59, 999};
    static const CalendarTime first = {1601, 1, 0, 1, 0, 0, 0, 0};
    static const CalendarTime cycle = {2001, 1, 0, 1, 0, 0, 0, 0};
    CalendarTime bad = moment;
    CalendarTime back;
    uint64_t ticks = 0;

    host_expect("the epoch", calendar_to_filetime(&epoch, &ticks));
    host_expect("its count", ticks == 0x019DB1DED53E8000ULL);
    host_expect("a moment", calendar_to_filetime(&moment, &ticks));
    host_expect("its count", ticks == 0x01DD6D2210B97C50ULL);
    host_expect("back", calendar_from_filetime(ticks, &back));
    host_expect_u32("year", back.year, 2026);
    host_expect_u32("month", back.month, 11);
    host_expect_u32("day", back.day, 5);
    host_expect_u32("Thursday", back.day_of_week, 4);
    host_expect_u32("hour", back.hour, 12);
    host_expect_u32("minute", back.minute, 34);
    host_expect_u32("second", back.second, 56);
    host_expect_u32("milliseconds", back.milliseconds, 789);

    host_expect("February 29", calendar_to_filetime(&leap, &ticks));
    host_expect("its count", ticks == 0x01BF8311163618F0ULL);
    host_expect("back", calendar_from_filetime(ticks, &back));
    host_expect_u32("still February", back.month, 2);
    host_expect_u32("the 29th", back.day, 29);
    host_expect_u32("one ms short of March", back.milliseconds, 999);

    host_expect("the first day", calendar_to_filetime(&first, &ticks));
    host_expect("is zero", ticks == 0);
    host_expect("a new 400-year cycle", calendar_to_filetime(&cycle, &ticks));
    host_expect("back", calendar_from_filetime(ticks, &back));
    host_expect_u32("its year", back.year, 2001);
    host_expect_u32("January 1", back.day, 1);

    /* A whole year of days is the next year's first day, not the year's 366th. */
    host_expect("1602-01-01", calendar_from_filetime(365ULL * 864000000000ULL, &back));
    host_expect_u32("the next year", back.year, 1602);
    host_expect_u32("in January", back.month, 1);
    host_expect_u32("its first day", back.day, 1);

    bad.day = 31;
    host_expect("November 31 refused", !calendar_to_filetime(&bad, &ticks));
    bad = moment;
    bad.milliseconds = 1000;
    host_expect("1000 ms refused", !calendar_to_filetime(&bad, &ticks));
    host_expect("the top bit refused", !calendar_from_filetime(0x8000000000000000ULL, &back));
}

/*
 * FAT's stamps: DOS's first moment, a moment with an odd second and
 * milliseconds, FAT's last, and the years either side of what FAT holds.
 */
static void test_dos(void)
{
    static const CalendarTime first = {1980, 1, 0, 1, 0, 0, 0, 0};
    static const CalendarTime moment = {2026, 11, 0, 10, 21, 13, 47, 259};
    static const CalendarTime last = {2107, 12, 0, 31, 23, 59, 59, 999};
    CalendarTime before = first;
    CalendarTime after = last;
    CalendarTime bad = moment;
    CalendarDosStamp stamp = {0, 0, 0};

    host_expect("DOS's first day", calendar_to_dos(&first, &stamp));
    host_expect_u32("its date", stamp.date, 0x0021);
    host_expect_u32("its time", stamp.time, 0);
    host_expect_u32("no hundredths", stamp.hundredths, 0);

    host_expect("a moment", calendar_to_dos(&moment, &stamp));
    host_expect_u32("its date", stamp.date, (46U << 9) | (11U << 5) | 10U);
    host_expect_u32("its time to the even second", stamp.time, (21U << 11) | (13U << 5) | 23U);
    host_expect_u32("the odd second and 25 hundredths", stamp.hundredths, 125);

    host_expect("FAT's last moment", calendar_to_dos(&last, &stamp));
    host_expect_u32("its date", stamp.date, 0xFF9F);
    host_expect_u32("its time", stamp.time, 0xBF7D);
    host_expect_u32("its hundredths", stamp.hundredths, 199);

    before.year = 1979;
    after.year = 2108;
    host_expect("1979 refused", !calendar_to_dos(&before, &stamp));
    host_expect("2108 refused", !calendar_to_dos(&after, &stamp));
    bad.day = 31;
    host_expect("November 31 refused", !calendar_to_dos(&bad, &stamp));
    bad = moment;
    bad.second = 60;
    host_expect("second 60 refused", !calendar_to_dos(&bad, &stamp));

    CalendarTime back;
    CalendarDosStamp odd = {(46U << 9) | (11U << 5) | 10U, (21U << 11) | (13U << 5) | 23U, 125};
    CalendarDosStamp no_month = {(46U << 9) | 10U, 0, 0};
    CalendarDosStamp past = {0x0021, 0, 200};

    host_expect("a stamp back", calendar_from_dos(&odd, &back));
    host_expect_u32("its year", back.year, 2026);
    host_expect_u32("its month", back.month, 11);
    host_expect_u32("its day", back.day, 10);
    host_expect_u32("a Tuesday", back.day_of_week, 2);
    host_expect_u32("its hour", back.hour, 21);
    host_expect_u32("its minute", back.minute, 13);
    host_expect_u32("its odd second", back.second, 47);
    host_expect_u32("its milliseconds", back.milliseconds, 250);
    host_expect("month 0 refused", !calendar_from_dos(&no_month, &back));
    host_expect("200 hundredths refused", !calendar_from_dos(&past, &back));
}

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

    test_filetime();
    test_dos();
}
