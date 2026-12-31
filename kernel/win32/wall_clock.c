/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "wall_clock.h"

#include <stdint.h>

#include "rtc.h"

/* The years of DOS's clock, the only ones Windows 95 lets a program set. */
#define FIRST_YEAR 1980U
#define LAST_YEAR 2099U

#define LAST_MILLISECOND 999U

/*
 * What is added to the chip's moment, in FILETIME's steps. It wraps round, so
 * a time before the chip's is a large number here.
 */
static uint64_t moved;

/*
 * The chip's moment. Its register for the weekday is not used: it holds
 * whatever the BIOS last put there. The milliseconds go by the PC's tick
 * (ADR-356).
 */
static bool chip_moment(uint64_t *moment_out)
{
    RtcTime time;

    if (!rtc_read(&time)) {
        return false;
    }

    CalendarTime read = {time.year, time.month,  0,           time.day,
                         time.hour, time.minute, time.second, time.millisecond};

    return calendar_to_filetime(&read, moment_out);
}

bool wall_clock_read(CalendarTime *time_out)
{
    uint64_t chip;

    return chip_moment(&chip) && calendar_from_filetime(chip + moved, time_out);
}

bool wall_clock_set(const CalendarTime *time)
{
    bool exists = time->hour < 24 && time->minute < 60 && time->second < 60;
    uint64_t chip;
    uint64_t moment;
    CalendarTime wanted;

    if (time->year < FIRST_YEAR || time->year > LAST_YEAR || !chip_moment(&chip) ||
        !calendar_from_filetime(chip + moved, &wanted)) {
        return false;
    }
    wanted.year = time->year;
    wanted.month = time->month;
    wanted.day = time->day;
    if (exists) {
        wanted.hour = time->hour;
        wanted.minute = time->minute;
        wanted.second = time->second;
        wanted.milliseconds =
            time->milliseconds < LAST_MILLISECOND ? time->milliseconds : LAST_MILLISECOND;
    }
    if (!calendar_to_filetime(&wanted, &moment)) {
        return false;
    }
    moved = moment - chip;

    return exists;
}
