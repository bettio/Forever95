/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "calendar.h"
#include "libk.h"
#include "process.h"
#include "rtc.h"

/* What a clock that cannot be read answers: DOS's first day (PROVISIONAL). */
#define UNREADABLE_YEAR 1980U

/*
 * The CMOS clock keeps the machine's local time, as DOS and Windows 95 leave
 * it, so there is no zone to apply. It has no milliseconds (0, PROVISIONAL),
 * and the weekday is worked out from the date rather than taken from the
 * clock's own register, which holds whatever the BIOS last put there.
 */
void kernel32_local_time(SYSTEMTIME *now)
{
    RtcTime time;

    memset(now, 0, sizeof(*now));

    if (rtc_read(&time) && calendar_valid(time.year, time.month, time.day) && time.hour < 24 &&
        time.minute < 60 && time.second < 60) {
        now->wYear = time.year;
        now->wMonth = time.month;
        now->wDay = time.day;
        now->wHour = time.hour;
        now->wMinute = time.minute;
        now->wSecond = time.second;
    } else {
        now->wYear = UNREADABLE_YEAR;
        now->wMonth = 1;
        now->wDay = 1;
    }
    now->wDayOfWeek = (WORD) calendar_weekday(now->wYear, now->wMonth, now->wDay);
}

void WINAPI k32_GetLocalTime(SYSTEMTIME *lpSystemTime)
{
    SYSTEMTIME now;

    kernel32_local_time(&now);

    /* The call cannot report failure, so a block the program cannot have is a fault (ADR-057). */
    if (!process_copy_out(lpSystemTime, &now, sizeof(now))) {
        process_abort("GetLocalTime");
    }
}

/*
 * The reference machine's zone (Q53GAME tz, tzname): GMT, no bias, an hour
 * forward from the last Sunday of March to the last Sunday of October, and
 * standard time when it answered, in November. The clock here is read as
 * local time and never as summer time (PROVISIONAL), so the zone always
 * answers standard and the system time is the local time.
 */
static void put_name(WORD *out, const char *name)
{
    uint32_t i = 0;

    for (; name[i] != '\0'; i++) {
        out[i] = (uint8_t) name[i];
    }
    out[i] = 0;
}

DWORD WINAPI k32_GetTimeZoneInformation(TIME_ZONE_INFORMATION *lpTimeZoneInformation)
{
    TIME_ZONE_INFORMATION zone;

    memset(&zone, 0, sizeof(zone));
    put_name(zone.StandardName, "GMT Standard Time");
    zone.StandardDate.wMonth = 10;
    zone.StandardDate.wDay = 5;
    zone.StandardDate.wHour = 3;
    put_name(zone.DaylightName, "GMT Daylight Time");
    zone.DaylightDate.wMonth = 3;
    zone.DaylightDate.wDay = 5;
    zone.DaylightDate.wHour = 1;
    zone.DaylightBias = -60;

    if (!process_copy_out(lpTimeZoneInformation, &zone, sizeof(zone))) {
        thread_set_last_error(ERROR_NOACCESS);
        return TIME_ZONE_ID_INVALID;
    }

    return TIME_ZONE_ID_STANDARD;
}

void WINAPI k32_GetSystemTime(SYSTEMTIME *lpSystemTime)
{
    SYSTEMTIME now;

    kernel32_local_time(&now);
    if (!process_copy_out(lpSystemTime, &now, sizeof(now))) {
        process_abort("GetSystemTime");
    }
}

static void to_calendar(const SYSTEMTIME *time, CalendarTime *out)
{
    out->year = time->wYear;
    out->month = time->wMonth;
    out->day_of_week = time->wDayOfWeek;
    out->day = time->wDay;
    out->hour = time->wHour;
    out->minute = time->wMinute;
    out->second = time->wSecond;
    out->milliseconds = time->wMilliseconds;
}

BOOL WINAPI k32_SystemTimeToFileTime(const SYSTEMTIME *lpSystemTime, FILETIME *lpFileTime)
{
    SYSTEMTIME time;
    CalendarTime moment;
    uint64_t ticks;
    FILETIME file_time;

    if (!process_copy_in(&time, lpSystemTime, sizeof(time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    to_calendar(&time, &moment);
    if (!calendar_to_filetime(&moment, &ticks)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    file_time.dwLowDateTime = (DWORD) ticks;
    file_time.dwHighDateTime = (DWORD) (ticks >> 32);
    if (!process_copy_out(lpFileTime, &file_time, sizeof(file_time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_FileTimeToSystemTime(const FILETIME *lpFileTime, SYSTEMTIME *lpSystemTime)
{
    FILETIME file_time;
    CalendarTime moment;
    SYSTEMTIME time;

    if (!process_copy_in(&file_time, lpFileTime, sizeof(file_time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (!calendar_from_filetime(
            ((uint64_t) file_time.dwHighDateTime << 32) | file_time.dwLowDateTime, &moment)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }
    time.wYear = (WORD) moment.year;
    time.wMonth = (WORD) moment.month;
    time.wDayOfWeek = (WORD) moment.day_of_week;
    time.wDay = (WORD) moment.day;
    time.wHour = (WORD) moment.hour;
    time.wMinute = (WORD) moment.minute;
    time.wSecond = (WORD) moment.second;
    time.wMilliseconds = (WORD) moment.milliseconds;
    if (!process_copy_out(lpSystemTime, &time, sizeof(time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* With no bias, local and system file times are the same count. */
static BOOL copy_file_time(const FILETIME *from, FILETIME *to)
{
    FILETIME file_time;

    if (!process_copy_in(&file_time, from, sizeof(file_time)) ||
        !process_copy_out(to, &file_time, sizeof(file_time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

BOOL WINAPI k32_FileTimeToLocalFileTime(const FILETIME *lpFileTime, FILETIME *lpLocalFileTime)
{
    return copy_file_time(lpFileTime, lpLocalFileTime);
}

BOOL WINAPI k32_LocalFileTimeToFileTime(const FILETIME *lpLocalFileTime, FILETIME *lpFileTime)
{
    return copy_file_time(lpLocalFileTime, lpFileTime);
}

/*
 * Windows 95 sets the machine's clock; this one is the host's and stays as it
 * is, so the call is refused as access denied (PROVISIONAL: unmeasured).
 */
BOOL WINAPI k32_SetLocalTime(const SYSTEMTIME *lpSystemTime)
{
    (void) lpSystemTime;

    thread_set_last_error(ERROR_ACCESS_DENIED);

    return FALSE;
}
