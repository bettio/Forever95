/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * DirectDraw's caps: the two sizes taken, every word written up to the size
 * given and none past it, the video memory in the driver's alone, and the
 * memory a screen leaves.
 */

#include "host_test.h"

#include "ddraw_caps.h"

#define PATTERN 0xA5A5A5A5U
#define BUFFER_WORDS (DDRAW_CAPS_WORDS + 4U)

static void fill_pattern(uint32_t *words)
{
    for (uint32_t index = 0; index < BUFFER_WORDS; index++) {
        words[index] = PATTERN;
    }
}

static void test_sizes(void)
{
    host_expect("DirectX 3's", ddraw_caps_size_taken(DDRAW_CAPS_SIZE_DX3));
    host_expect("DirectX 5's", ddraw_caps_size_taken(DDRAW_CAPS_SIZE_DX5));
    host_expect("none", !ddraw_caps_size_taken(0));
    host_expect("one word short", !ddraw_caps_size_taken(DDRAW_CAPS_SIZE_DX3 - 4));
    host_expect("DirectX 6's", !ddraw_caps_size_taken(0x17C));
}

/* Every word up to the size is written, the ones past it left alone. */
static void test_written(uint32_t size)
{
    uint32_t words[BUFFER_WORDS];
    uint32_t patterned = 0;

    fill_pattern(words);
    ddraw_caps_fill(DdrawCapsDriver, size, 0x1000, 0x800, words);
    for (uint32_t index = 0; index < size / 4U; index++) {
        patterned += words[index] == PATTERN;
    }
    host_expect_u32("every word written", patterned, 0);
    host_expect_u32("the size", words[DDRAW_CAPS_WORD_SIZE], size);
    for (uint32_t index = size / 4U; index < BUFFER_WORDS; index++) {
        host_expect_u32("nothing past the size", words[index], PATTERN);
    }
}

static void test_kinds(void)
{
    uint32_t driver[BUFFER_WORDS];
    uint32_t emulation[BUFFER_WORDS];

    ddraw_caps_fill(DdrawCapsDriver, DDRAW_CAPS_SIZE_DX5, 0x2D4000, 0x200000, driver);
    ddraw_caps_fill(DdrawCapsEmulation, DDRAW_CAPS_SIZE_DX5, 0x2D4000, 0x200000, emulation);
    host_expect_u32("driver total", driver[DDRAW_CAPS_WORD_VIDEO_TOTAL], 0x2D4000);
    host_expect_u32("driver free", driver[DDRAW_CAPS_WORD_VIDEO_FREE], 0x200000);
    host_expect_u32("no blitter", driver[DDRAW_CAPS_WORD_CAPS] & 0x00000040U, 0);
    host_expect_u32("emulation total", emulation[DDRAW_CAPS_WORD_VIDEO_TOTAL], 0);
    host_expect_u32("emulation free", emulation[DDRAW_CAPS_WORD_VIDEO_FREE], 0);
    host_expect_u32("emulation blits", emulation[DDRAW_CAPS_WORD_CAPS] & 0x00000040U, 0x40);
    host_expect_u32("emulation fills", emulation[DDRAW_CAPS_WORD_CAPS] & 0x04000000U, 0x04000000U);
    host_expect_u32("source keys", emulation[DDRAW_CAPS_WORD_CKEY_CAPS] & 0x00000200U, 0x200);
    host_expect_u32("palettes", emulation[DDRAW_CAPS_WORD_CAPS] & 0x00008000U, 0x8000);
    host_expect_u32("of 4 and of 8 bits", emulation[DDRAW_CAPS_WORD_PAL_CAPS], 0x45);
    host_expect_u32("none the driver's", driver[DDRAW_CAPS_WORD_PAL_CAPS], 0);
    host_expect_u32("driver's surfaces in video memory",
                    driver[DDRAW_CAPS_WORD_SURFACE_CAPS] & 0x4800U, 0x4000U);
    host_expect_u32("emulation's in system memory",
                    emulation[DDRAW_CAPS_WORD_SURFACE_CAPS] & 0x4800U, 0x0800U);
}

static void test_video_total(void)
{
    host_expect_u32("640x480x32", ddraw_caps_video_total(0, 640, 480, 4), 0x400000 - 1228800);
    host_expect_u32("800x600x16", ddraw_caps_video_total(0, 800, 600, 2), 0x400000 - 960000);
    host_expect_u32("1280x1024x32 leaves none", ddraw_caps_video_total(0, 1280, 1024, 4), 0);
    host_expect_u32("a side past the largest", ddraw_caps_video_total(0, 0x10000, 1, 1), 0);
    host_expect_u32("a 16 MiB card at 1280x1024x16",
                    ddraw_caps_video_total(0x1000000, 1280, 1024, 2), 0xD80000);
    host_expect_u32("a 16 MiB card at 1280x1024x32",
                    ddraw_caps_video_total(0x1000000, 1280, 1024, 4), 0xB00000);
}

void test_ddraw_caps(void)
{
    test_sizes();
    test_written(DDRAW_CAPS_SIZE_DX3);
    test_written(DDRAW_CAPS_SIZE_DX5);
    test_kinds();
    test_video_total();
}
