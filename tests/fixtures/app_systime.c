/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The system time program, against a clock the harness starts at 2026-10-31
 * 13:05:09: GetTimeZoneInformation as Q53GAME saw the reference machine's
 * zone, GetSystemTime equal to the local time there, FILETIME counts there
 * and back, a count with its top bit set read as Windows 95 read it (Q55FILE
 * huge), a date that does not exist refused with the last error kept (Q55FILE
 * s2f), and DosDateTimeToFileTime carrying fields out of range as Windows 95
 * does (Q75FIO2 dos). SetLocalTime sets the clock, which goes on from there,
 * and refuses dates and times that do not exist. It reports what it found in
 * its exit status (ADR-029).
 */

#include "app_checks.h"
#include "app_support.h"

typedef struct
{
    unsigned short wYear;
    unsigned short wMonth;
    unsigned short wDayOfWeek;
    unsigned short wDay;
    unsigned short wHour;
    unsigned short wMinute;
    unsigned short wSecond;
    unsigned short wMilliseconds;
} SYSTEMTIME;

typedef struct
{
    unsigned long dwLowDateTime;
    unsigned long dwHighDateTime;
} FILETIME;

typedef struct
{
    long Bias;
    unsigned short StandardName[32];
    SYSTEMTIME StandardDate;
    long StandardBias;
    unsigned short DaylightName[32];
    SYSTEMTIME DaylightDate;
    long DaylightBias;
} TIME_ZONE_INFORMATION;

__declspec(dllimport) unsigned long __stdcall GetTimeZoneInformation(TIME_ZONE_INFORMATION *lpTzi);
__declspec(dllimport) void __stdcall GetSystemTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) void __stdcall GetLocalTime(SYSTEMTIME *lpSystemTime);
__declspec(dllimport) int __stdcall SystemTimeToFileTime(const SYSTEMTIME *lpSystemTime,
                                                         FILETIME *lpFileTime);
__declspec(dllimport) int __stdcall FileTimeToSystemTime(const FILETIME *lpFileTime,
                                                         SYSTEMTIME *lpSystemTime);
__declspec(dllimport) int __stdcall FileTimeToLocalFileTime(const FILETIME *lpFileTime,
                                                            FILETIME *lpLocalFileTime);
__declspec(dllimport) int __stdcall LocalFileTimeToFileTime(const FILETIME *lpLocalFileTime,
                                                            FILETIME *lpFileTime);
__declspec(dllimport) int __stdcall SetLocalTime(const SYSTEMTIME *lpSystemTime);
__declspec(dllimport) int __stdcall DosDateTimeToFileTime(unsigned short wFatDate,
                                                          unsigned short wFatTime,
                                                          FILETIME *lpFileTime);
__declspec(dllimport) unsigned long __stdcall GetLastError(void);
__declspec(dllimport) void __stdcall SetLastError(unsigned long dwErrCode);
__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

#define ERROR_INVALID_PARAMETER 87
/* A last error no call here sets, to see it kept. */
#define KEPT_ERROR 0x1234UL

static unsigned long before_call;
static int stack_balanced = 1;

#define CALL(expression)                                                                           \
    (before_call = app_stack_pointer(), (expression));                                             \
    stack_balanced = stack_balanced && before_call == app_stack_pointer()

static int same_name(const unsigned short *wide, const char *name)
{
    unsigned long i;

    for (i = 0; name[i] != '\0'; i++) {
        if (wide[i] != (unsigned char) name[i]) {
            return 0;
        }
    }

    return wide[i] == 0;
}

static int zone_right(void)
{
    TIME_ZONE_INFORMATION zone;
    unsigned long answer;

    CALL(answer = GetTimeZoneInformation(&zone));

    return answer == 1 && zone.Bias == 0 && zone.StandardBias == 0 && zone.DaylightBias == -60 &&
           same_name(zone.StandardName, "GMT Standard Time") && zone.StandardDate.wMonth == 10 &&
           zone.StandardDate.wDay == 5 && zone.StandardDate.wHour == 3 &&
           zone.DaylightDate.wMonth == 3 && zone.DaylightDate.wDay == 5;
}

static int system_time_right(void)
{
    SYSTEMTIME utc;
    SYSTEMTIME local;

    CALL(GetSystemTime(&utc));
    CALL(GetLocalTime(&local));

    return utc.wYear == 2026 && utc.wMonth == 10 && utc.wDay == 31 && utc.wDayOfWeek == 6 &&
           utc.wHour == local.wHour && utc.wMinute == local.wMinute && utc.wHour == 13;
}

/*
 * 2026-11-05 12:34:56.789 is 0x01DD6D2210B97C50 ticks, 2000-02-29
 * 23:59:59.999 0x01BF8311163618F0, and 1601-01-01 is 0.
 */
static int file_time_right(void)
{
    static const SYSTEMTIME moment = {2026, 11, 0, 5, 12, 34, 56, 789};
    static const SYSTEMTIME leap = {2000, 2, 0, 29, 23, 59, 59, 999};
    SYSTEMTIME back;
    FILETIME ticks;
    FILETIME local;
    int answer;
    int right;

    CALL(answer = SystemTimeToFileTime(&moment, &ticks));
    right = answer && ticks.dwLowDateTime == 0x10B97C50UL && ticks.dwHighDateTime == 0x01DD6D22UL;
    CALL(answer = FileTimeToSystemTime(&ticks, &back));
    right = right && answer && back.wYear == 2026 && back.wMonth == 11 && back.wDay == 5 &&
            back.wDayOfWeek == 4 && back.wHour == 12 && back.wMinute == 34 &&
            back.wSecond == 56 && back.wMilliseconds == 789;
    CALL(answer = SystemTimeToFileTime(&leap, &ticks));
    right = right && answer && ticks.dwLowDateTime == 0x163618F0UL &&
            ticks.dwHighDateTime == 0x01BF8311UL;
    CALL(answer = FileTimeToLocalFileTime(&ticks, &local));
    right = right && answer && local.dwLowDateTime == ticks.dwLowDateTime &&
            local.dwHighDateTime == ticks.dwHighDateTime;
    CALL(answer = LocalFileTimeToFileTime(&local, &ticks));
    right = right && answer && local.dwLowDateTime == ticks.dwLowDateTime;
    ticks.dwLowDateTime = 0;
    ticks.dwHighDateTime = 0;
    CALL(answer = FileTimeToSystemTime(&ticks, &back));
    right = right && answer && back.wYear == 1601 && back.wMonth == 1 && back.wDay == 1 &&
            back.wDayOfWeek == 1;
    ticks.dwHighDateTime = 0x80000000UL;
    CALL(answer = FileTimeToSystemTime(&ticks, &back));

    return right && answer && back.wYear == 650 && back.wMonth == 5 && back.wDay == 10 &&
           back.wDayOfWeek == 2 && back.wHour == 1190 && back.wMinute == 14 &&
           back.wSecond == 41 && back.wMilliseconds == 819;
}

static int set_refused(const SYSTEMTIME *time)
{
    int answer;

    SetLastError(0);
    CALL(answer = SetLocalTime(time));

    return !answer && GetLastError() == ERROR_INVALID_PARAMETER;
}

static int is_date(const SYSTEMTIME *time, unsigned int year, unsigned int month, unsigned int day)
{
    return time->wYear == year && time->wMonth == month && time->wDay == day;
}

/*
 * A date that does not exist, and one outside DOS's years, leave the clock as
 * it is. A time of day that does not exist is refused too, but leaves it at the
 * date it came with, for Windows 95 sets that first.
 */
static int refusals_right(void)
{
    static const SYSTEMTIME nonsense = {2026, 2, 0, 29, 0, 0, 0, 0};
    static const SYSTEMTIME early = {1979, 12, 0, 31, 0, 0, 0, 0};
    static const SYSTEMTIME far_off = {2100, 1, 0, 1, 0, 0, 0, 0};
    static const SYSTEMTIME hour = {2026, 2, 0, 26, 24, 0, 0, 0};
    static const SYSTEMTIME minute = {2026, 2, 0, 27, 0, 60, 0, 0};
    static const SYSTEMTIME second = {2026, 2, 0, 28, 0, 0, 60, 0};
    FILETIME ticks = {0, 0};
    SYSTEMTIME before;
    SYSTEMTIME now;
    int answer;
    int right;

    SetLastError(KEPT_ERROR);
    CALL(answer = SystemTimeToFileTime(&nonsense, &ticks));
    right = !answer && GetLastError() == KEPT_ERROR;

    CALL(GetLocalTime(&before));
    right = set_refused(&nonsense) && set_refused(&early) && set_refused(&far_off) && right;
    CALL(GetLocalTime(&now));
    right = is_date(&now, before.wYear, before.wMonth, before.wDay) && right;

    right = set_refused(&hour) && right;
    CALL(GetLocalTime(&now));
    right = is_date(&now, 2026, 2, 26) && now.wHour == before.wHour && right;
    right = set_refused(&minute) && right;
    CALL(GetLocalTime(&now));
    right = is_date(&now, 2026, 2, 27) && right;
    right = set_refused(&second) && right;
    CALL(GetLocalTime(&now));

    return is_date(&now, 2026, 2, 28) && now.wHour == before.wHour && right;
}

/*
 * The clock set half a second before a year's end, by a program that has the
 * weekday wrong, goes on into the new year. Windows 95's is up to a sixteenth
 * of a second behind what it was given. 2,500 milliseconds are no more than
 * 999: the second they are in ends at once.
 */
static int set_right(void)
{
    static const SYSTEMTIME eve = {1999, 12, 1, 31, 23, 59, 59, 500};
    static const SYSTEMTIME over = {1980, 1, 0, 1, 1, 2, 3, 2500};
    SYSTEMTIME now;
    SYSTEMTIME system;
    int answer;
    int right;

    SetLastError(KEPT_ERROR);
    CALL(answer = SetLocalTime(&eve));
    CALL(GetLocalTime(&now));
    CALL(GetSystemTime(&system));
    right = answer && GetLastError() == KEPT_ERROR && is_date(&now, 1999, 12, 31) &&
            now.wDayOfWeek == 5 && now.wHour == 23 && now.wMinute == 59 && now.wSecond == 59 &&
            is_date(&system, 1999, 12, 31) && system.wSecond == 59;
    CALL(Sleep(1000));
    CALL(GetLocalTime(&now));
    right = is_date(&now, 2000, 1, 1) && now.wDayOfWeek == 6 && now.wHour == 0 &&
            now.wMinute == 0 && right;

    CALL(answer = SetLocalTime(&over));
    CALL(GetLocalTime(&now));

    return answer && is_date(&now, 1980, 1, 1) && now.wHour == 1 && now.wMinute == 2 &&
           (now.wSecond == 3 || now.wSecond == 4) && right;
}

static int dos_count_is(unsigned short date, unsigned short time, unsigned long high,
                        unsigned long low)
{
    FILETIME ticks = {0xEEEEEEEEUL, 0xEEEEEEEEUL};
    int answer;

    SetLastError(KEPT_ERROR);
    CALL(answer = DosDateTimeToFileTime(date, time, &ticks));

    return answer && GetLastError() == KEPT_ERROR && ticks.dwHighDateTime == high &&
           ticks.dwLowDateTime == low;
}

/*
 * Q75FIO2 dos: 1996, month 13, day 15 is 1997-01-15 13:45:26; 31:59:58 on
 * 1996-07-15 is 07:59:58 the day after; 2107-12-31 23:59:58 wraps to
 * 1971-11-25 17:31:42; a date and a time of 0 are a count of 0.
 */
static int dos_carried_right(void)
{
    return dos_count_is(0x21AF, 0x6DAD, 0x01BC02EAUL, 0x5CAD5F00UL) &&
           dos_count_is(0x20EF, 0xFF7D, 0x01BB72ECUL, 0xC83B5300UL) &&
           dos_count_is(0xFF9F, 0xBF7D, 0x019FD301UL, 0x913C5300UL) &&
           dos_count_is(0, 0, 0, 0);
}

void mainCRTStartup(void)
{
    unsigned long checks = 0;

    if (zone_right()) {
        checks |= APP_SYSTIME_ZONE;
    }
    if (system_time_right()) {
        checks |= APP_SYSTIME_SYSTEM;
    }
    if (file_time_right()) {
        checks |= APP_SYSTIME_FILE_TIME;
    }
    if (refusals_right()) {
        checks |= APP_SYSTIME_REFUSED;
    }
    if (dos_carried_right()) {
        checks |= APP_SYSTIME_DOS_CARRIED;
    }
    if (set_right()) {
        checks |= APP_SYSTIME_SET;
    }
    if (stack_balanced) {
        checks |= APP_SYSTIME_STACK_BALANCE;
    }

    SetLastError(0);
    ExitProcess(APP_CHECKS_STATUS(checks));
}
