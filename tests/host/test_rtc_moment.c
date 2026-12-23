/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A moment past the clock chip's whole second (ADR-356): counted by the timer
 * and held inside the second the chip shows, then told as Windows 95 tells it.
 */

#include "host_test.h"

#include "rtc_moment.h"

/* The minute's 58th second began when the timer said this, soon to come round. */
#define BEGAN 0xFFFFFE00U

static void expect_into(const char *what, uint8_t second, uint32_t after, uint32_t into,
                        bool agrees)
{
    RtcSecond began = {BEGAN, 58};
    bool found = !agrees;

    host_expect_u32(what, rtc_into_second(&began, second, BEGAN + after, &found), into);
    host_expect(what, found == agrees);
    host_expect(what, began.at == BEGAN && began.second == 58);
}

/* A timer that tells nothing any more: the chip's second counts from a tick before this moment. */
static void expect_lost(const char *what, uint8_t second, uint32_t after)
{
    RtcSecond began = {BEGAN, 58};
    bool agrees = true;

    host_expect_u32(what, rtc_into_second(&began, second, BEGAN + after, &agrees), 55);
    host_expect(what, !agrees);
    host_expect_u32("counted on from there",
                    rtc_into_second(&began, second, BEGAN + after + 345U, &agrees), 400);
    host_expect("in the chip's second", agrees);
}

static void test_into_second(void)
{
    expect_into("the start itself", 58, 0, 0, true);
    expect_into("the same second, the timer gone round", 58, 750, 750, true);
    expect_into("its last millisecond", 58, 999, 999, true);
    expect_into("the next second", 59, 1000, 0, true);
    expect_into("the next minute", 0, 2345, 345, true);
    expect_into("an hour later", 58, 3600000U + 12U, 12, true);

    /* The timer a little fast or a little slow: never outside the chip's second. */
    expect_into("ahead by a step", 58, 1003, 999, false);
    expect_into("ahead by a step at the minute's end", 59, 2003, 999, false);
    expect_into("behind by a step", 59, 996, 0, false);
    expect_into("behind by a tick", 59, 946, 0, false);
    expect_into("behind at the minute's end", 0, 1996, 0, false);

    /* Ticks that were lost, a machine that was stopped, a clock that was set. */
    expect_lost("behind by more than a tick", 59, 945);
    expect_lost("behind by many seconds", 20, 996);
    expect_lost("ahead by two", 58, 2003);
}

/* A moment of the day in milliseconds, set back to its tick. */
static uint32_t told(uint32_t moment)
{
    RtcTime time = {2026, 12, 23, 0, 0, 0, 0};

    time.millisecond = (uint16_t) (moment % 1000U);
    moment /= 1000U;
    time.second = (uint8_t) (moment % 60U);
    time.minute = (uint8_t) (moment / 60U % 60U);
    time.hour = (uint8_t) (moment / 3600U);
    rtc_to_last_tick(&time);
    host_expect("the date stays", time.year == 2026 && time.month == 12 && time.day == 23);
    host_expect("fields in range",
                time.hour < 24 && time.minute < 60 && time.second < 60 && time.millisecond < 1000);

    return ((time.hour * 60U + time.minute) * 60U + time.second) * 1000U + time.millisecond;
}

static void test_last_tick(void)
{
    /* A tick begins 54.925, 109.85, 988.66 and 1043.58 ms after midnight. */
    host_expect_u32("before the first", told(54), 0);
    host_expect_u32("the first", told(55), 50);
    host_expect_u32("the second", told(110), 100);
    host_expect_u32("a second's last", told(989), 980);
    host_expect_u32("still that one in the next second", told(1043), 980);
    host_expect_u32("the next second's first", told(1044), 1040);
    host_expect_u32("noon's", told(43200000U), 43199980U);
    host_expect_u32("the day's last", told(86399999U), 86399960U);

    /* A tick into any second of the day, the last tick is in it. */
    bool inside = true;

    for (uint32_t second = 0; second < 86400U; second++) {
        inside = inside && told(second * 1000U + RTC_TICK_MS) >= second * 1000U;
    }
    host_expect("a tick in every second's first", inside);

    /* Five minutes from 09:58: steps of 5 or 6 hundredths, never ahead and never a tick behind. */
    uint32_t last = told(35880000U);
    uint32_t steps = 0;
    bool right = true;

    for (uint32_t moment = 35880000U; moment < 36180000U; moment++) {
        uint32_t now = told(moment);

        right = right && now <= moment && moment - now < 65U;
        if (now != last) {
            right = right && (now - last == 50U || now - last == 60U);
            steps++;
        }
        last = now;
    }
    host_expect("steps of a tick", right);
    host_expect_u32("a tick's in five minutes", steps, 5462);
}

void test_rtc_moment(void)
{
    test_into_second();
    test_last_tick();
}
