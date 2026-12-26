/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectDraw's mode list: each of the display's sizes once, in its order, at
 * 8, 16 and 32 bits; a full list cut where it is full; and the filters.
 */

#include "host_test.h"

#include "ddraw_modes.h"

static void test_list(void)
{
    static const uint32_t widths[] = {640, 800, 640, 1024, 800};
    static const uint32_t heights[] = {480, 600, 480, 768, 600};
    DdrawMode modes[DDRAW_MODES_MAX];
    uint32_t count = ddraw_modes_list(widths, heights, 5, modes, DDRAW_MODES_MAX);

    host_expect_u32("three sizes, three depths", count, 9);
    host_expect_u32("first width", modes[0].width, 640);
    host_expect_u32("first depth", modes[0].bits, 8);
    host_expect_u32("then 16", modes[1].bits, 16);
    host_expect_u32("then 32", modes[2].bits, 32);
    host_expect_u32("same size", modes[2].height, 480);
    host_expect_u32("then 800", modes[3].width, 800);
    host_expect_u32("then 1024", modes[6].width, 1024);
    host_expect_u32("1024 tall", modes[8].height, 768);
    host_expect_u32("refresh", modes[8].refresh, 0);
}

static void test_full(void)
{
    static const uint32_t widths[] = {640, 800};
    static const uint32_t heights[] = {480, 600};
    DdrawMode modes[4];

    host_expect_u32("cut where full", ddraw_modes_list(widths, heights, 2, modes, 4), 4);
    host_expect_u32("the last one in", modes[3].width, 800);
    host_expect_u32("nothing", ddraw_modes_list(widths, heights, 0, modes, 3), 0);
}

static void test_match(void)
{
    DdrawMode mode = {800, 600, 16, 0};
    DdrawMode filter = {800, 480, 32, 60};

    host_expect("no flags, any mode", ddraw_modes_match(&mode, 0, &filter));
    host_expect("the width", ddraw_modes_match(&mode, DDRAW_MODE_WIDTH, &filter));
    host_expect("the height", !ddraw_modes_match(&mode, DDRAW_MODE_HEIGHT, &filter));
    host_expect("the depth", !ddraw_modes_match(&mode, DDRAW_MODE_PIXELFORMAT, &filter));
    host_expect("the refresh", !ddraw_modes_match(&mode, DDRAW_MODE_REFRESHRATE, &filter));
    filter.bits = 16;
    host_expect("width and depth",
                ddraw_modes_match(&mode, DDRAW_MODE_WIDTH | DDRAW_MODE_PIXELFORMAT, &filter));
    host_expect("other flags unread", ddraw_modes_match(&mode, 0x00000001U, &filter));
}

void test_ddraw_modes(void)
{
    test_list();
    test_full();
    test_match();
}
