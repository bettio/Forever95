/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _RTC_MOMENT_H_
#define _RTC_MOMENT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "rtc.h"

/*
 * What a moment is past the clock chip's whole second (ADR-356): the timer
 * says how far into it, and it is told as Windows 95 tells it. Pure, so the
 * host tests it.
 */

/* A second's start: the timer's milliseconds then, and which of the minute's it was. */
typedef struct RtcSecond
{
    uint32_t at;
    uint8_t second;
} RtcSecond;

/* The PC's tick, 54.925 ms, rounded up. */
#define RTC_TICK_MS 55U

/**
 * @brief The milliseconds since the second the chip shows began
 *
 * The chip is right about the second, whatever the timer makes of it, and a
 * later answer is never an earlier time. A timer a second ahead gets the
 * second's end, and one behind by less than a tick its start. Any other has
 * lost its count: the second is taken to have begun a tick ago, so that its
 * last tick is in it too.
 *
 * @param began A second's start; the one now taken, where the count was lost
 * @param second The second the chip shows now, 0 to 59
 * @param now The timer's milliseconds now
 * @param agrees_out Whether the timer is in that second too
 * @return 0 to 999
 */
uint32_t rtc_into_second(RtcSecond *began, uint8_t second, uint32_t now, bool *agrees_out);

/**
 * @brief Set a moment back to the PC's last tick, cut to the hundredth
 *
 * Windows 95 tells the time so: twenty moments that Q76STAMP read in two runs
 * are whole hundredths, all on one grid of 54.9 ms. PROVISIONAL: that the
 * grid begins at midnight, as DOS counts its ticks.
 *
 * @param time Its date stays
 */
void rtc_to_last_tick(RtcTime *time);

#ifdef __cplusplus
}
#endif

#endif /* _RTC_MOMENT_H_ */
