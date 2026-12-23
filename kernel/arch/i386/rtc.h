/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RTC_H_
#define _RTC_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#define RTC_IRQ_LINE 8U

/*
 * A date and time as the CMOS clock keeps them, decoded to binary and 24
 * hours, as they were at the PC's last tick, in whole hundredths (ADR-356).
 */
typedef struct RtcTime
{
    uint16_t year;
    uint8_t month;
    uint8_t day;
    uint8_t hour;
    uint8_t minute;
    uint8_t second;
    uint16_t millisecond;
} RtcTime;

/* The timer's milliseconds, which never go back. */
typedef uint32_t (*rtc_timer_t)(void);

/**
 * @brief Open the chip's line and have it say when its next second begins
 *
 * No time is read before this call. One read before that second begins may have
 * its milliseconds wrong, never its second.
 */
void rtc_init(rtc_timer_t timer);

/**
 * @brief The seconds register as the clock keeps it, read between updates
 *
 * Only good for telling one second from the next: it is not decoded.
 */
uint8_t rtc_seconds_raw(void);

/**
 * @brief The date and time the CMOS clock holds
 *
 * @return false if two reads never agreed, which a clock that ticks once a
 *         second cannot do for long
 */
bool rtc_read(RtcTime *time_out);

#ifdef __cplusplus
}
#endif

#endif /* _RTC_H_ */
