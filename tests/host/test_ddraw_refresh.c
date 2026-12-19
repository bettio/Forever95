/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "../../programs/ddraw/ddraw_refresh.h"
#include "host_test.h"

/* The performance counter's clock, a refresh at 60 Hz, and 800x600's lines. */
#define FREQUENCY 1193180U
#define RATE 60U
#define VISIBLE 600U
#define PERIOD 19886U
#define LINES 630U
#define ACTIVE 18939U
#define UNTOUCHED 0xA5A5A5A5U

static DdrawRefresh made(uint32_t frequency, uint32_t rate, uint32_t visible)
{
    DdrawRefresh refresh = {0, 0, 0};

    host_expect("made", ddraw_refresh_make(&refresh, frequency, rate, visible));
    return refresh;
}

static void test_make(void)
{
    DdrawRefresh refresh = made(FREQUENCY, RATE, VISIBLE);
    DdrawRefresh small = made(FREQUENCY, RATE, 10);

    host_expect_u32("a period", refresh.period, PERIOD);
    host_expect_u32("its lines, a twentieth more", refresh.lines, LINES);
    host_expect_u32("its visible part", refresh.active, ACTIVE);
    host_expect_u32("a blank of one line at least", small.lines, 11);
    host_expect("no rate", !ddraw_refresh_make(&refresh, FREQUENCY, 0, VISIBLE));
    host_expect("no lines", !ddraw_refresh_make(&refresh, FREQUENCY, RATE, 0));
    host_expect("too many lines", !ddraw_refresh_make(&refresh, FREQUENCY, RATE, 8193));
    host_expect("a clock slower than the rate", !ddraw_refresh_make(&refresh, 59, RATE, VISIBLE));
}

static void test_blank(void)
{
    DdrawRefresh refresh = made(FREQUENCY, RATE, VISIBLE);
    uint64_t late = ((uint64_t) 3 << 32) + 12345U;

    host_expect("the start", !ddraw_refresh_in_blank(&refresh, 0));
    host_expect("the last visible count", !ddraw_refresh_in_blank(&refresh, ACTIVE - 1));
    host_expect("the blank's start", ddraw_refresh_in_blank(&refresh, ACTIVE));
    host_expect("the period's last count", ddraw_refresh_in_blank(&refresh, PERIOD - 1));
    host_expect("the next refresh", !ddraw_refresh_in_blank(&refresh, PERIOD));
    host_expect("past 32 bits",
                ddraw_refresh_in_blank(&refresh, late) == (late % PERIOD >= ACTIVE));
    host_expect("past 32 bits, at the blank",
                ddraw_refresh_in_blank(&refresh, late - late % PERIOD + ACTIVE));
}

static void test_line(void)
{
    DdrawRefresh refresh = made(FREQUENCY, RATE, VISIBLE);
    uint64_t late = ((uint64_t) 7 << 32) + 999U;
    uint32_t line = UNTOUCHED;

    host_expect("the first line", ddraw_refresh_line(&refresh, 0, &line) && line == 0);
    host_expect("a line in the middle", ddraw_refresh_line(&refresh, PERIOD / 2, &line));
    host_expect_u32("its number", line, (uint32_t) ((uint64_t) (PERIOD / 2) * LINES / PERIOD));
    host_expect("the last visible count", ddraw_refresh_line(&refresh, ACTIVE - 1, &line));
    host_expect_u32("the last line", line, VISIBLE - 1);
    line = UNTOUCHED;
    host_expect("none in the blank", !ddraw_refresh_line(&refresh, ACTIVE, &line));
    host_expect_u32("the blank leaves it", line, UNTOUCHED);
    host_expect("past 32 bits", ddraw_refresh_line(&refresh, late - late % PERIOD + 1000U, &line));
    host_expect_u32("its number", line, (uint32_t) ((uint64_t) 1000U * LINES / PERIOD));
}

static void test_waits(void)
{
    DdrawRefresh refresh = made(FREQUENCY, RATE, VISIBLE);
    uint64_t late = ((uint64_t) 5 << 32) + 77U;
    uint64_t late_start = late - late % PERIOD;

    host_expect_u64("the blank's begin, from the start", ddraw_refresh_blank_begins(&refresh, 0),
                    ACTIVE);
    host_expect_u64("from within the blank: the next", ddraw_refresh_blank_begins(&refresh, ACTIVE),
                    PERIOD + ACTIVE);
    host_expect_u64("from its last count", ddraw_refresh_blank_begins(&refresh, PERIOD - 1),
                    PERIOD + ACTIVE);
    host_expect_u64("past 32 bits", ddraw_refresh_blank_begins(&refresh, late),
                    late % PERIOD < ACTIVE ? late_start + ACTIVE : late_start + PERIOD + ACTIVE);
    host_expect_u64("the blank's end, from the start", ddraw_refresh_blank_ends(&refresh, 0),
                    PERIOD);
    host_expect_u64("from within the blank", ddraw_refresh_blank_ends(&refresh, ACTIVE + 5),
                    PERIOD);
    host_expect_u64("from a refresh's start: the next", ddraw_refresh_blank_ends(&refresh, PERIOD),
                    2 * (uint64_t) PERIOD);
    host_expect_u64("past 32 bits", ddraw_refresh_blank_ends(&refresh, late), late_start + PERIOD);
}

/* A period over 2^31, where a step's remainder carries out of 32 bits. */
static void test_long_period(void)
{
    DdrawRefresh refresh = made(0xFFFFFFFFU, 1, VISIBLE);
    uint64_t period = 0xFFFFFFFFU;
    uint64_t active = period * VISIBLE / LINES;
    uint64_t start = 5 * period;

    host_expect_u32("its visible part", refresh.active, (uint32_t) active);
    host_expect("before its blank", !ddraw_refresh_in_blank(&refresh, start + active - 1));
    host_expect("in its blank", ddraw_refresh_in_blank(&refresh, start + active));
    host_expect_u64("the next blank", ddraw_refresh_blank_begins(&refresh, start + 3),
                    start + active);
}

/* At the counter's 1,193 counts a millisecond, a wait sleeps all but its last tick. */
static void test_sleep(void)
{
    host_expect_u32("nothing left", ddraw_refresh_sleep(0, FREQUENCY), 0);
    host_expect_u32("a tick left", ddraw_refresh_sleep(10U * 1193U, FREQUENCY), 0);
    host_expect_u32("a millisecond more", ddraw_refresh_sleep(11U * 1193U, FREQUENCY), 1);
    host_expect_u32("a refresh left", ddraw_refresh_sleep(PERIOD, FREQUENCY), 6);
    host_expect_u32("two and a half ticks", ddraw_refresh_sleep(25U * 1193U, FREQUENCY), 15);
    host_expect_u32("past 32 bits of milliseconds",
                    ddraw_refresh_sleep((uint64_t) 1 << 45, FREQUENCY), 0xFFFFFFF5U);
    host_expect_u32("past 32 bits of counts", ddraw_refresh_sleep((uint64_t) 1 << 33, FREQUENCY),
                    (uint32_t) (((uint64_t) 1 << 33) / 1193U) - 10U);
    host_expect_u32("a clock under a kilohertz", ddraw_refresh_sleep(25, 500), 15);
}

void test_ddraw_refresh(void)
{
    test_make();
    test_blank();
    test_line();
    test_waits();
    test_long_period();
    test_sleep();
}
