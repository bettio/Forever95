/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "rtc_moment.h"

#define SECOND_MS 1000U
#define MINUTE_SECONDS 60U
#define HOUR_MINUTES 60U

/*
 * A tick is 65536 of the timer's counts, and a second 1193182: 596591 ticks
 * take 32768000 ms, which is 125 times 2 to the 18th.
 */
#define TICKS_IN_SPAN 596591U
#define SPAN_SHIFT 18U
#define SPAN_REST 125U

/* A tick is 5.49254 hundredths: the whole ones, and the rest over 2 to the 32nd. */
#define TICK_HUNDREDTHS 5U
#define TICK_HUNDREDTHS_REST 0x7E171BE7U

uint32_t rtc_into_second(RtcSecond *began, uint8_t second, uint32_t now, bool *agrees_out)
{
    uint32_t passed = now - began->at;
    uint32_t counted = (began->second + passed / SECOND_MS) % MINUTE_SECONDS;
    uint32_t into = passed % SECOND_MS;

    *agrees_out = counted == second;
    if (counted == second) {
        return into;
    }
    if (counted == (second + 1U) % MINUTE_SECONDS) {
        return SECOND_MS - 1U;
    }
    if ((counted + 1U) % MINUTE_SECONDS == second && into + RTC_TICK_MS > SECOND_MS) {
        return 0;
    }
    began->at = now - RTC_TICK_MS;
    began->second = second;

    return RTC_TICK_MS;
}

void rtc_to_last_tick(RtcTime *time)
{
    uint32_t seconds = (time->hour * HOUR_MINUTES + time->minute) * MINUTE_SECONDS + time->second;
    uint32_t moment = seconds * SECOND_MS + time->millisecond;
    uint32_t tick = (uint32_t) (((uint64_t) moment * TICKS_IN_SPAN) >> SPAN_SHIFT) / SPAN_REST;
    uint32_t hundredths =
        tick * TICK_HUNDREDTHS + (uint32_t) (((uint64_t) tick * TICK_HUNDREDTHS_REST) >> 32);

    time->millisecond = (uint16_t) (hundredths % 100U * 10U);
    seconds = hundredths / 100U;
    time->second = (uint8_t) (seconds % MINUTE_SECONDS);
    time->minute = (uint8_t) (seconds / MINUTE_SECONDS % HOUR_MINUTES);
    time->hour = (uint8_t) (seconds / (MINUTE_SECONDS * HOUR_MINUTES));
}
