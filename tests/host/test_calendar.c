/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The calendar the time calls use: leap years, month lengths, which dates
 * exist, and weekdays, against dates whose weekday is known. 1995-08-24 is
 * the Thursday Q25NLS formats. Then Q55FILE's conversions, read from its
 * trace at run time: every count Windows 95's FileTimeToSystemTime turned into
 * a date, and every stamp its FileTimeToDosDateTime made of a fixed moment;
 * and Q75FIO2's, every count its DosDateTimeToFileTime made of a stamp, the
 * ones that name no moment among them.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "calendar.h"

#define CALENDAR_STRINGIFY_INNER(x) #x
#define CALENDAR_STRINGIFY(x) CALENDAR_STRINGIFY_INNER(x)
#define CALENDAR_RESULTS CALENDAR_STRINGIFY(FOREVER95_W95T_RESULTS)

/* The probe's fixed moments its "dos" lines convert, by label (Q55FILE.C, q55_fixed). */
typedef struct
{
    const char *label;
    uint64_t filetime;
} CalendarFixedMoment;

static const CalendarFixedMoment calendar_q55_fixed[] = {
    {"t0", 0x01BB7253E156CC07ULL},    {"t1", 0x01BA72042F9835D0ULL},
    {"y1970", 0x019DB1DED53E8000ULL}, {"y1979", 0x01A8E79FE13CE980ULL},
    {"y2107", 0x023868B866D29300ULL},
};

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

/* An "ftime" line: a count, and the SYSTEMTIME Windows 95 made of it. */
static void test_q55_system_time(const char *line)
{
    unsigned int high, low, year, month, day, hour, minute, second, milliseconds, weekday;
    const char *at = strstr(line, "|hi=");
    CalendarTime moment;

    host_expect("an ftime line reads",
                at != NULL && sscanf(at, "|hi=0x%x|lo=0x%x|d=%u-%u-%u|t=%u:%u:%u.%u|dow=%u", &high,
                                     &low, &year, &month, &day, &hour, &minute, &second,
                                     &milliseconds, &weekday) == 10);
    if (at == NULL) {
        return;
    }
    calendar_from_signed_filetime(((uint64_t) high << 32) | low, &moment);
    host_expect(line, (moment.year & 0xFFFFU) == year && moment.month == month &&
                          moment.day == day && (moment.hour & 0xFFFFU) == hour &&
                          moment.minute == minute && moment.second == second &&
                          moment.milliseconds == milliseconds && moment.day_of_week == weekday);
}

/* A "dos" line: one of the fixed moments, refused (r=0) or stamped with a date and a time. */
static void test_q55_dos(const char *line)
{
    char label[16];
    unsigned int done, date, time;
    const char *at = strstr(line, "|f=");
    const char *stamp = strstr(line, "|date=");
    const CalendarFixedMoment *fixed = NULL;
    CalendarDosStamp got;

    host_expect("a dos line reads", at != NULL && stamp != NULL &&
                                        sscanf(at, "|f=%15[^|]|r=%u", label, &done) == 2 &&
                                        sscanf(stamp, "|date=0x%x|time=0x%x", &date, &time) == 2);
    if (at == NULL || stamp == NULL) {
        return;
    }
    for (size_t i = 0; i < sizeof(calendar_q55_fixed) / sizeof(calendar_q55_fixed[0]); i++) {
        if (strcmp(calendar_q55_fixed[i].label, label) == 0) {
            fixed = &calendar_q55_fixed[i];
        }
    }
    host_expect("a dos line's moment is known", fixed != NULL);
    if (fixed == NULL) {
        return;
    }
    if (done == 0) {
        host_expect(line, !calendar_filetime_to_dos(fixed->filetime, &got));
    } else {
        host_expect(line, calendar_filetime_to_dos(fixed->filetime, &got) && got.date == date &&
                              got.time == time);
    }
}

static void test_q55(void)
{
    FILE *file = fopen(CALENDAR_RESULTS "/Q55FILE.TXT", "rb");
    char line[256];
    uint32_t times = 0;
    uint32_t stamps = 0;

    host_expect("the Q55FILE trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "Q55FILE|ftime|", 14) == 0) {
            test_q55_system_time(line);
            times++;
        } else if (strncmp(line, "Q55FILE|dos|", 12) == 0) {
            test_q55_dos(line);
            stamps++;
        }
    }
    fclose(file);
    host_expect_u32("Q55FILE's ftime lines", times, 27);
    host_expect_u32("Q55FILE's dos lines", stamps, 5);
}

/* Q75FIO2's dos cases, by label, as the probe packs them (Q75FIO2.C, q75_dostime). */
#define CALENDAR_DATE(year, month, day) ((((year) - 1980U) << 9) | ((month) << 5) | (day))
#define CALENDAR_CLOCK(hour, minute, units) (((hour) << 11) | ((minute) << 5) | (units))
#define CALENDAR_Q75_DATE CALENDAR_DATE(1996U, 7U, 15U)
#define CALENDAR_Q75_CLOCK CALENDAR_CLOCK(13U, 45U, 13U)

typedef struct
{
    const char *label;
    uint32_t date;
    uint32_t clock;
} CalendarDosCase;

static const CalendarDosCase calendar_q75_cases[] = {
    {"ok", CALENDAR_Q75_DATE, CALENDAR_Q75_CLOCK},
    {"zero", 0, 0},
    {"month0", CALENDAR_DATE(1996U, 0U, 15U), CALENDAR_Q75_CLOCK},
    {"month13", CALENDAR_DATE(1996U, 13U, 15U), CALENDAR_Q75_CLOCK},
    {"day0", CALENDAR_DATE(1996U, 7U, 0U), CALENDAR_Q75_CLOCK},
    {"apr31", CALENDAR_DATE(1996U, 4U, 31U), CALENDAR_Q75_CLOCK},
    {"feb29_96", CALENDAR_DATE(1996U, 2U, 29U), CALENDAR_Q75_CLOCK},
    {"feb30_96", CALENDAR_DATE(1996U, 2U, 30U), CALENDAR_Q75_CLOCK},
    {"feb29_97", CALENDAR_DATE(1997U, 2U, 29U), CALENDAR_Q75_CLOCK},
    {"minute59", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 59U, 0U)},
    {"minute60", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 60U, 0U)},
    {"minute61", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 61U, 0U)},
    {"hour23", CALENDAR_Q75_DATE, CALENDAR_CLOCK(23U, 59U, 29U)},
    {"hour24", CALENDAR_Q75_DATE, CALENDAR_CLOCK(24U, 0U, 0U)},
    {"hour31", CALENDAR_Q75_DATE, CALENDAR_CLOCK(31U, 59U, 29U)},
    {"units29", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 45U, 29U)},
    {"units30", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 45U, 30U)},
    {"units31", CALENDAR_Q75_DATE, CALENDAR_CLOCK(13U, 45U, 31U)},
    {"y2107", CALENDAR_DATE(2107U, 12U, 31U), CALENDAR_CLOCK(23U, 59U, 29U)},
    {"y2108", CALENDAR_DATE(2108U, 1U, 1U), 0},
    {"date_hi", 0x10000U | CALENDAR_Q75_DATE, CALENDAR_Q75_CLOCK},
    {"clock_hi", CALENDAR_Q75_DATE, 0x10000U | CALENDAR_Q75_CLOCK},
};

/* A "dos" line: a case's date and time, and the count Windows 95's DosDateTimeToFileTime gave. */
static void test_q75_dos(const char *line)
{
    char label[16];
    unsigned int high;
    unsigned int low;
    const char *at = strstr(line, "|c=");
    const CalendarDosCase *found = NULL;

    host_expect("a dos line reads",
                at != NULL &&
                    sscanf(at, "|c=%15[^|]|r=1|err=keep|hi=0x%x|lo=0x%x", label, &high, &low) == 3);
    if (at == NULL) {
        return;
    }
    for (size_t i = 0; i < sizeof(calendar_q75_cases) / sizeof(calendar_q75_cases[0]); i++) {
        if (strcmp(calendar_q75_cases[i].label, label) == 0) {
            found = &calendar_q75_cases[i];
        }
    }
    host_expect("a dos line's case is known", found != NULL);
    if (found == NULL) {
        return;
    }
    host_expect(line,
                calendar_dos_to_filetime_carried((uint16_t) found->date, (uint16_t) found->clock) ==
                    (((uint64_t) high << 32) | low));
}

/* A stamp's date above its time, as a FAT server keeps them. */
#define CALENDAR_STAMP(year, month, day, hour, minute, units)                                      \
    ((CALENDAR_DATE(year, month, day) << 16) | CALENDAR_CLOCK(hour, minute, units))

/* The even second after a stamp's, each field carrying into the next. */
static void test_dos_after(void)
{
    host_expect_u32("two seconds on",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 7U, 15U, 13U, 45U, 6U)),
                    CALENDAR_STAMP(1996U, 7U, 15U, 13U, 45U, 7U));
    host_expect_u32("into the minute",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 7U, 15U, 13U, 45U, 29U)),
                    CALENDAR_STAMP(1996U, 7U, 15U, 13U, 46U, 0U));
    host_expect_u32("into the hour",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 7U, 15U, 13U, 59U, 29U)),
                    CALENDAR_STAMP(1996U, 7U, 15U, 14U, 0U, 0U));
    host_expect_u32("into the day",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 7U, 15U, 23U, 59U, 29U)),
                    CALENDAR_STAMP(1996U, 7U, 16U, 0U, 0U, 0U));
    host_expect_u32("to February 29",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 2U, 28U, 23U, 59U, 29U)),
                    CALENDAR_STAMP(1996U, 2U, 29U, 0U, 0U, 0U));
    host_expect_u32("past February 28",
                    calendar_dos_after(CALENDAR_STAMP(1997U, 2U, 28U, 23U, 59U, 29U)),
                    CALENDAR_STAMP(1997U, 3U, 1U, 0U, 0U, 0U));
    host_expect_u32("into the year",
                    calendar_dos_after(CALENDAR_STAMP(1996U, 12U, 31U, 23U, 59U, 29U)),
                    CALENDAR_STAMP(1997U, 1U, 1U, 0U, 0U, 0U));
    host_expect_u32("FAT's last moment",
                    calendar_dos_after(CALENDAR_STAMP(2107U, 12U, 31U, 23U, 59U, 29U)),
                    CALENDAR_STAMP(2107U, 12U, 31U, 23U, 59U, 29U));
}

static void test_q75(void)
{
    FILE *file = fopen(CALENDAR_RESULTS "/Q75FIO2.TXT", "rb");
    char line[256];
    uint32_t counts = 0;

    host_expect("the Q75FIO2 trace can be read", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        line[strcspn(line, "\r\n")] = '\0';
        if (strncmp(line, "Q75FIO2|dos|", 12) == 0) {
            test_q75_dos(line);
            counts++;
        }
    }
    fclose(file);
    host_expect_u32("Q75FIO2's dos lines", counts, 22);

    /*
     * 2107's wrap came a day late for 2100's February 29 among the years
     * before it, so 2100 counts one in itself too, and its March 1st is the
     * Gregorian 2nd (PROVISIONAL past the trace).
     */
    host_expect("2100-03-01, after a February 29 (75:22's rule)",
                calendar_dos_to_filetime_carried(0xF061U, 0) == 0x022FA089682D0000ULL);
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
    test_q55();
    test_q75();
    test_dos_after();
}
