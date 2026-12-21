/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "look.h"

static void check_place(void)
{
    SetupLookPlace place;

    host_expect_u32("look.sidebar_640", (uint32_t) setup_look_sidebar_width(640), 192);
    host_expect_u32("look.sidebar_800", (uint32_t) setup_look_sidebar_width(800), 240);
    host_expect_u32("look.sidebar_none", (uint32_t) setup_look_sidebar_width(0), 0);

    /* Centred in the 448 pixels right of a 192-pixel sidebar, and on the screen's height. */
    place = setup_look_place(640, 480, 351, 317);
    host_expect_u32("look.place_x", (uint32_t) place.x, 240);
    host_expect_u32("look.place_y", (uint32_t) place.y, 81);
    /* Wider than that part: against the screen's right edge, over the sidebar. */
    place = setup_look_place(640, 480, 500, 317);
    host_expect_u32("look.place_wide", (uint32_t) place.x, 140);
    /* Wider and taller than the screen: its top left corner on the screen's. */
    place = setup_look_place(640, 480, 700, 520);
    host_expect_u32("look.place_whole_x", (uint32_t) place.x, 0);
    host_expect_u32("look.place_whole_y", (uint32_t) place.y, 0);
}

static void check_fill(void)
{
    host_expect_u32("look.fill_none", (uint32_t) setup_look_fill(100, 0, 10), 0);
    host_expect_u32("look.fill_half", (uint32_t) setup_look_fill(100, 5, 10), 50);
    host_expect_u32("look.fill_third", (uint32_t) setup_look_fill(100, 1, 3), 33);
    host_expect_u32("look.fill_all", (uint32_t) setup_look_fill(100, 10, 10), 100);
    host_expect_u32("look.fill_past", (uint32_t) setup_look_fill(100, 11, 10), 100);
    host_expect_u32("look.fill_no_total", (uint32_t) setup_look_fill(100, 0, 0), 0);
    host_expect_u32("look.fill_no_bar", (uint32_t) setup_look_fill(0, 5, 10), 0);
    host_expect_u32("look.fill_negative", (uint32_t) setup_look_fill(-4, 5, 10), 0);
    /* Totals past 16 bits, whose products would pass 32 bits unscaled. */
    host_expect_u32("look.fill_big_half", (uint32_t) setup_look_fill(300, 0x18000, 0x30000), 150);
    host_expect_u32("look.fill_big_quarter",
                    (uint32_t) setup_look_fill(400, 0x40000000U, 0xFFFFFFFFU), 100);
    /* A bar as wide as the steps are many. */
    host_expect_u32("look.fill_wide", (uint32_t) setup_look_fill(60000, 40000, 50000), 48000);
}

static void check_minutes(void)
{
    host_expect_u32("look.minutes_unknown_start", setup_look_minutes_left(0, 100, 60000),
                    SETUP_LOOK_TIME_UNKNOWN);
    host_expect_u32("look.minutes_unknown_soon", setup_look_minutes_left(50, 100, 4999),
                    SETUP_LOOK_TIME_UNKNOWN);
    host_expect_u32("look.minutes_unknown_little", setup_look_minutes_left(4, 100, 60000),
                    SETUP_LOOK_TIME_UNKNOWN);
    host_expect_u32("look.minutes_twentieth", setup_look_minutes_left(5, 100, 60000), 19);
    /* 10 of 100 in a minute: 90 more at six seconds each, nine minutes. */
    host_expect_u32("look.minutes_pace", setup_look_minutes_left(10, 100, 60000), 9);
    /* Half in 61 seconds: 61 more, rounded up to two minutes. */
    host_expect_u32("look.minutes_round_up", setup_look_minutes_left(50, 100, 61000), 2);
    host_expect_u32("look.minutes_last", setup_look_minutes_left(99, 100, 60000), 1);
    host_expect_u32("look.minutes_done", setup_look_minutes_left(100, 100, 60000), 0);
    host_expect_u32("look.minutes_no_work", setup_look_minutes_left(0, 0, 0), 0);
    /* A crawl past what the sidebar says. */
    host_expect_u32("look.minutes_most", setup_look_minutes_left(1, 2, 0xF0000000U),
                    SETUP_LOOK_MINUTES_MOST);
    /* Steps past 16 bits. */
    host_expect_u32("look.minutes_big", setup_look_minutes_left(0x80000, 0x100000, 120000), 2);
}

static void check_time_text(void)
{
    char text[SETUP_LOOK_TIME_TEXT_SIZE];
    char small[16];

    setup_look_time_text(SETUP_LOOK_TIME_UNKNOWN, text, sizeof(text));
    host_expect_string("look.text_unknown", text, "");
    setup_look_time_text(0, text, sizeof(text));
    host_expect_string("look.text_less", text, "Setup will finish in less than a minute.");
    setup_look_time_text(1, text, sizeof(text));
    host_expect_string("look.text_one", text, "Setup will finish in about a minute.");
    setup_look_time_text(9, text, sizeof(text));
    host_expect_string("look.text_nine", text, "Setup will finish in about 9 minutes.");
    setup_look_time_text(SETUP_LOOK_MINUTES_MOST, text, sizeof(text));
    host_expect_string("look.text_most", text, "Setup will finish in about 999 minutes.");
    /* Too small a buffer gets nothing rather than half a sentence. */
    setup_look_time_text(9, small, sizeof(small));
    host_expect_string("look.text_small", small, "");
}

void test_setup_look(void)
{
    check_place();
    check_fill();
    check_minutes();
    check_time_text();
}
