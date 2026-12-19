/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectDraw's pixel formats: the words each is described by, every one read
 * back as itself, and the descriptions our surfaces cannot hold refused.
 */

#include "host_test.h"

#include "ddraw_format.h"

static DdrawPixelWords words_of(uint32_t flags, uint32_t bits, uint32_t red, uint32_t green,
                                uint32_t blue)
{
    DdrawPixelWords words = {flags, 0, bits, red, green, blue, 0};

    return words;
}

static void test_described(void)
{
    DdrawPixelWords words;

    ddraw_format_words(DdrawFormatRgb565, &words);
    host_expect_u32("565 flags", words.flags, DDRAW_PIXEL_RGB);
    host_expect_u32("565 bits", words.bits, 16);
    host_expect_u32("565 red", words.red, 0xF800);
    host_expect_u32("565 green", words.green, 0x07E0);
    host_expect_u32("565 blue", words.blue, 0x001F);
    host_expect_u32("565 alpha", words.alpha, 0);

    ddraw_format_words(DdrawFormatRgb555, &words);
    host_expect_u32("555 red", words.red, 0x7C00);
    host_expect_u32("555 green", words.green, 0x03E0);

    ddraw_format_words(DdrawFormatPalette8, &words);
    host_expect_u32("8-bit flags", words.flags, DDRAW_PIXEL_INDEXED8 | DDRAW_PIXEL_RGB);
    host_expect_u32("8-bit bits", words.bits, 8);
    host_expect_u32("8-bit masks", words.red | words.green | words.blue, 0);

    ddraw_format_words(DdrawFormatRgb32, &words);
    host_expect_u32("32 bits", words.bits, 32);
    host_expect_u32("32 red", words.red, 0xFF0000);

    words.flags = 0x1234;
    ddraw_format_words(DdrawFormatNone, &words);
    host_expect_u32("none clears", words.flags | words.bits, 0);
}

static void test_round_trip(void)
{
    static const ddraw_format_t all[] = {DdrawFormatPalette8, DdrawFormatRgb555, DdrawFormatRgb565,
                                         DdrawFormatRgb24, DdrawFormatRgb32};
    static const uint32_t bytes[] = {1, 2, 2, 3, 4};

    for (uint32_t index = 0; index < sizeof(all) / sizeof(all[0]); index++) {
        DdrawPixelWords words;

        ddraw_format_words(all[index], &words);
        host_expect_u32("read back as itself", ddraw_format_read(&words), all[index]);
        host_expect_u32("bytes a pixel", ddraw_format_bytes(all[index]), bytes[index]);
    }
    host_expect_u32("no bytes for none", ddraw_format_bytes(DdrawFormatNone), 0);
}

static void test_read(void)
{
    DdrawPixelWords words;

    words = words_of(DDRAW_PIXEL_INDEXED8, 8, 0, 0, 0);
    host_expect_u32("indexes without RGB", ddraw_format_read(&words), DdrawFormatPalette8);
    words = words_of(DDRAW_PIXEL_INDEXED8 | DDRAW_PIXEL_RGB, 8, 1, 2, 3);
    host_expect_u32("indexes' masks unread", ddraw_format_read(&words), DdrawFormatPalette8);
    words = words_of(DDRAW_PIXEL_INDEXED8 | DDRAW_PIXEL_RGB, 16, 0, 0, 0);
    host_expect_u32("16-bit indexes", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_INDEXED4 | DDRAW_PIXEL_RGB, 4, 0, 0, 0);
    host_expect_u32("4-bit indexes", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_INDEXED8 | DDRAW_PIXEL_INDEXED_TO8, 8, 0, 0, 0);
    host_expect_u32("two kinds of indexes", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_RGB | DDRAW_PIXEL_FOURCC, 16, 0xF800, 0x07E0, 0x001F);
    host_expect_u32("a FOURCC", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_RGB, 16, 0x001F, 0x07E0, 0xF800);
    host_expect_u32("5-6-5 the other way", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_RGB, 16, 0x0F00, 0x00F0, 0x000F);
    host_expect_u32("4-4-4", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_RGB, 32, 0x0000FF, 0x00FF00, 0xFF0000);
    host_expect_u32("32 bits as BGR", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(DDRAW_PIXEL_RGB | 0x1, 32, 0xFF0000, 0x00FF00, 0x0000FF);
    host_expect_u32("alpha pixels", ddraw_format_read(&words), DdrawFormatNone);
    words = words_of(0, 16, 0xF800, 0x07E0, 0x001F);
    host_expect_u32("no flag", ddraw_format_read(&words), DdrawFormatNone);
}

static void test_depths(void)
{
    host_expect_u32("8", ddraw_format_of_depth(8), DdrawFormatPalette8);
    host_expect_u32("16", ddraw_format_of_depth(16), DdrawFormatRgb565);
    host_expect_u32("24", ddraw_format_of_depth(24), DdrawFormatRgb24);
    host_expect_u32("32", ddraw_format_of_depth(32), DdrawFormatRgb32);
    host_expect_u32("15", ddraw_format_of_depth(15), DdrawFormatNone);
    host_expect_u32("4", ddraw_format_of_depth(4), DdrawFormatNone);
    host_expect_u32("a 16-bit screen", ddraw_format_of_screen(16), DdrawFormatRgb555);
    host_expect_u32("a 32-bit screen", ddraw_format_of_screen(32), DdrawFormatRgb32);
    host_expect_u32("a 24-bit screen", ddraw_format_of_screen(24), DdrawFormatRgb24);
    host_expect_u32("an 8-bit screen", ddraw_format_of_screen(8), DdrawFormatPalette8);
    host_expect_u32("a 15-bit screen", ddraw_format_of_screen(15), DdrawFormatNone);
}

static void test_key_masks(void)
{
    host_expect_u32("an index", ddraw_format_key_mask(DdrawFormatPalette8), 0xFF);
    host_expect_u32("5-5-5", ddraw_format_key_mask(DdrawFormatRgb555), 0x7FFF);
    host_expect_u32("5-6-5", ddraw_format_key_mask(DdrawFormatRgb565), 0xFFFF);
    host_expect_u32("24 bits", ddraw_format_key_mask(DdrawFormatRgb24), 0xFFFFFF);
    host_expect_u32("32 bits, its top byte no colour's", ddraw_format_key_mask(DdrawFormatRgb32),
                    0xFFFFFF);
    host_expect_u32("no format", ddraw_format_key_mask(DdrawFormatNone), 0);
}

void test_ddraw_format(void)
{
    test_described();
    test_round_trip();
    test_read();
    test_depths();
    test_key_masks();
}
