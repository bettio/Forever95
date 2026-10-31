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
