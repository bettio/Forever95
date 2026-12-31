/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "calendar.h"
#include "libk.h"
#include "process.h"
#include "wall_clock.h"

/* What a clock that cannot be read answers: DOS's first day (PROVISIONAL). */
#define UNREADABLE_YEAR 1980U

/* The machine's clock keeps local time (wall_clock.h), so there is no zone to apply. */
void kernel32_local_time(SYSTEMTIME *now)
{
    CalendarTime time;

    if (!wall_clock_read(&time)) {
        time = (CalendarTime) {.year = UNREADABLE_YEAR,
                               .month = 1,
                               .day_of_week = calendar_weekday(UNREADABLE_YEAR, 1, 1),
                               .day = 1};
    }
    now->wYear = (WORD) time.year;
    now->wMonth = (WORD) time.month;
    now->wDayOfWeek = (WORD) time.day_of_week;
    now->wDay = (WORD) time.day;
    now->wHour = (WORD) time.hour;
    now->wMinute = (WORD) time.minute;
    now->wSecond = (WORD) time.second;
    now->wMilliseconds = (WORD) time.milliseconds;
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
    /* A date or time that does not exist fails with the last error kept (Q55FILE s2f). */
    if (!calendar_to_filetime(&moment, &ticks)) {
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

FILETIME kernel32_now_filetime(void)
{
    SYSTEMTIME now;
    CalendarTime moment;
    uint64_t ticks = 0;
    FILETIME file_time;

    kernel32_local_time(&now);
    to_calendar(&now, &moment);
    (void) calendar_to_filetime(&moment, &ticks);
    file_time.dwLowDateTime = (DWORD) ticks;
    file_time.dwHighDateTime = (DWORD) (ticks >> 32);

    return file_time;
}

/* A bad address is refused with 87, where GetSystemTime's faults (PROVISIONAL). */
void WINAPI k32_GetSystemTimeAsFileTime(FILETIME *lpSystemTimeAsFileTime)
{
    FILETIME now = kernel32_now_filetime();

    if (!process_copy_out(lpSystemTimeAsFileTime, &now, sizeof(now))) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
    }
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
    /* Every count reads as some moment, its top bit set too (Q55FILE huge). */
    calendar_from_signed_filetime(
        ((uint64_t) file_time.dwHighDateTime << 32) | file_time.dwLowDateTime, &moment);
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
 * The machine's clock goes on from the time given, for every program, until
 * the machine starts again. Windows 95 sets the PC's clock chip too, which is
 * left as it is here. The weekday is not looked at.
 */
BOOL WINAPI k32_SetLocalTime(const SYSTEMTIME *lpSystemTime)
{
    SYSTEMTIME given;
    CalendarTime time;

    if (!process_copy_in(&given, lpSystemTime, sizeof(given))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    to_calendar(&given, &time);
    if (!wall_clock_set(&time)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    return TRUE;
}

/* A FILETIME's 64-bit count, from the program's copy; false for a block it does not have. */
static bool read_filetime(const FILETIME *pointer, uint64_t *ticks_out)
{
    FILETIME file_time;

    if (!process_copy_in(&file_time, pointer, sizeof(file_time))) {
        return false;
    }
    *ticks_out = ((uint64_t) file_time.dwHighDateTime << 32) | file_time.dwLowDateTime;

    return true;
}

/* Q55FILE dos: a moment before 1980 is ERROR_INVALID_DATA, the outputs left as they were. */
BOOL WINAPI k32_FileTimeToDosDateTime(const FILETIME *lpFileTime, WORD *lpFatDate, WORD *lpFatTime)
{
    uint64_t ticks;
    CalendarDosStamp stamp;

    if (!read_filetime(lpFileTime, &ticks)) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    if (!calendar_filetime_to_dos(ticks, &stamp)) {
        thread_set_last_error(ERROR_INVALID_DATA);
        return FALSE;
    }

    WORD date = stamp.date;
    WORD time = stamp.time;

    if (!process_copy_out(lpFatDate, &date, sizeof(date)) ||
        !process_copy_out(lpFatTime, &time, sizeof(time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * Windows 95 refuses no stamp and keeps the last error (Q75FIO2 dos): the
 * fields of one that names no moment carry into the next.
 */
BOOL WINAPI k32_DosDateTimeToFileTime(DWORD wFatDate, DWORD wFatTime, FILETIME *lpFileTime)
{
    uint64_t ticks = calendar_dos_to_filetime_carried((uint16_t) wFatDate, (uint16_t) wFatTime);
    FILETIME file_time = {(DWORD) ticks, (DWORD) (ticks >> 32)};

    if (!process_copy_out(lpFileTime, &file_time, sizeof(file_time))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* The call cannot report failure, so a block the program cannot have is a fault (ADR-057). */
LONG WINAPI k32_CompareFileTime(const FILETIME *lpFileTime1, const FILETIME *lpFileTime2)
{
    uint64_t first;
    uint64_t second;

    if (!read_filetime(lpFileTime1, &first) || !read_filetime(lpFileTime2, &second)) {
        process_abort("CompareFileTime");
    }

    return first < second ? -1 : first > second ? 1 : 0;
}
