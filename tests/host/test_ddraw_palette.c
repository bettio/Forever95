/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectDraw's palettes: the flags that make one, the entries a call reaches,
 * the ends kept black and white, and Windows 95's default colours at the
 * indexes Q122PAL read.
 */

#include "host_test.h"

#include "ddraw_palette.h"

static void test_flags(void)
{
    host_expect_u32("8 bits", ddraw_palette_size(0x04), 256);
    host_expect_u32("all 256", ddraw_palette_size(0x44), 256);
    host_expect_u32("initialized", ddraw_palette_size(0x4C), 256);
    host_expect_u32("4 bits", ddraw_palette_size(0x01), 16);
    host_expect_u32("no depth", ddraw_palette_size(0), 0);
    host_expect_u32("no depth, all 256", ddraw_palette_size(0x40), 0);
    host_expect_u32("the primary's", ddraw_palette_size(0x14), 0);
    host_expect_u32("two depths", ddraw_palette_size(0x05), 0);
    host_expect_u32("said once", ddraw_palette_caps(0x4C), 0x44);
}

static void test_ranges(void)
{
    host_expect("all", ddraw_palette_range(256, 0, 256));
    host_expect("the last", ddraw_palette_range(256, 255, 1));
    host_expect("one past", !ddraw_palette_range(256, 255, 2));
    host_expect("none", !ddraw_palette_range(256, 0, 0));
    host_expect("from past the end", !ddraw_palette_range(256, 256, 1));
    host_expect("a count that wraps", !ddraw_palette_range(256, 1, 0xFFFFFFFFU));
}

static void test_ends(void)
{
    static DdrawPaletteEntry entries[256];

    entries[0].red = 9;
    entries[255].red = 9;
    entries[1].red = 9;
    ddraw_palette_keep_ends(0x44, entries);
    host_expect_u32("all 256 are the program's", ddraw_palette_xrgb(entries[0]), 0x090000);
    ddraw_palette_keep_ends(0x04, entries);
    host_expect_u32("black", ddraw_palette_xrgb(entries[0]), 0);
    host_expect_u32("white", ddraw_palette_xrgb(entries[255]), 0xFFFFFF);
    host_expect_u32("the rest", ddraw_palette_xrgb(entries[1]), 0x090000);
}

static void test_system(void)
{
    static const struct
    {
        uint32_t index;
        uint32_t xrgb;
    } read[] = {{0, 0x000000},   {1, 0x800000},   {9, 0xA6CAF0},  {10, 0x5F3F3F},
                {15, 0xFF3F3F},  {16, 0x3F5F3F},  {57, 0xFFFF3F}, {58, 0x3F3F5F},
                {245, 0xDFDFBF}, {246, 0xFFFBF0}, {255, 0xFFFFFF}};

    for (uint32_t index = 0; index < sizeof(read) / sizeof(read[0]); index++) {
        host_expect_u32("a default colour",
                        ddraw_palette_xrgb(ddraw_palette_system(read[index].index)),
                        read[index].xrgb);
    }
}

void test_ddraw_palette(void)
{
    test_flags();
    test_ranges();
    test_ends();
    test_system();
}
