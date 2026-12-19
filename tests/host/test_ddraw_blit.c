/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a blit does to pixels: fills in each pixel size with the bytes
 * around a view left alone, copies within one surface in each direction,
 * stretches to the nearest pixel, and source keys over a colour's bits.
 */

#include "host_test.h"

#include "ddraw_blit.h"

#include <stddef.h>

#define BLIT_BYTES 128U

static uint8_t blit_memory[BLIT_BYTES];
static uint8_t blit_expected[BLIT_BYTES];

static void blit_reset(uint8_t value)
{
    for (uint32_t index = 0; index < BLIT_BYTES; index++) {
        blit_memory[index] = value;
        blit_expected[index] = value;
    }
}

/* Every byte, each its own number, so a byte from the wrong place shows. */
static void blit_number(void)
{
    for (uint32_t index = 0; index < BLIT_BYTES; index++) {
        blit_memory[index] = (uint8_t) index;
        blit_expected[index] = (uint8_t) index;
    }
}

static DdrawView blit_view(uint32_t offset, uint32_t pitch, uint32_t width, uint32_t height,
                           uint32_t bytes)
{
    DdrawView view;

    view.pixels = blit_memory + offset;
    view.pitch = pitch;
    view.width = width;
    view.height = height;
    view.bytes_per_pixel = bytes;
    return view;
}

static void blit_expect_memory(const char *what)
{
    uint32_t wrong = BLIT_BYTES;

    for (uint32_t index = 0; index < BLIT_BYTES && wrong == BLIT_BYTES; index++) {
        if (blit_memory[index] != blit_expected[index]) {
            wrong = index;
        }
    }
    host_expect_u32(what, wrong, BLIT_BYTES);
}

/* Moves bytes the slow way, through a copy of the whole, as a reference. */
static void blit_expect_move(uint32_t to, uint32_t from, uint32_t pitch, uint32_t row_bytes,
                             uint32_t rows)
{
    uint8_t before[BLIT_BYTES];

    for (uint32_t index = 0; index < BLIT_BYTES; index++) {
        before[index] = blit_expected[index];
    }
    for (uint32_t y = 0; y < rows; y++) {
        for (uint32_t x = 0; x < row_bytes; x++) {
            blit_expected[to + y * pitch + x] = before[from + y * pitch + x];
        }
    }
}

static void test_fill(void)
{
    DdrawView view;

    blit_reset(0xAA);
    view = blit_view(4, 16, 2, 2, 4);
    ddraw_blit_fill(&view, 0x12345678U);
    for (uint32_t y = 0; y < 2; y++) {
        for (uint32_t x = 0; x < 2; x++) {
            blit_expected[4 + y * 16 + x * 4] = 0x78;
            blit_expected[5 + y * 16 + x * 4] = 0x56;
            blit_expected[6 + y * 16 + x * 4] = 0x34;
            blit_expected[7 + y * 16 + x * 4] = 0x12;
        }
    }
    blit_expect_memory("32 bits");

    blit_reset(0xAA);
    view = blit_view(2, 8, 3, 2, 2);
    ddraw_blit_fill(&view, 0xDEADBEEFU);
    for (uint32_t y = 0; y < 2; y++) {
        for (uint32_t x = 0; x < 3; x++) {
            blit_expected[2 + y * 8 + x * 2] = 0xEF;
            blit_expected[3 + y * 8 + x * 2] = 0xBE;
        }
    }
    blit_expect_memory("16 bits, the colour's low half");

    blit_reset(0xAA);
    view = blit_view(1, 8, 7, 1, 1);
    ddraw_blit_fill(&view, 0x123456EFU);
    for (uint32_t x = 0; x < 7; x++) {
        blit_expected[1 + x] = 0xEF;
    }
    blit_expect_memory("8 bits, the colour's low byte");

    blit_reset(0xAA);
    view = blit_view(0, 12, 3, 2, 3);
    ddraw_blit_fill(&view, 0xFF123456U);
    for (uint32_t y = 0; y < 2; y++) {
        for (uint32_t x = 0; x < 3; x++) {
            blit_expected[y * 12 + x * 3] = 0x56;
            blit_expected[1 + y * 12 + x * 3] = 0x34;
            blit_expected[2 + y * 12 + x * 3] = 0x12;
        }
    }
    blit_expect_memory("24 bits, three bytes");
}

static void test_copy(void)
{
    DdrawView to;
    DdrawView from;

    blit_number();
    to = blit_view(64, 16, 3, 2, 4);
    from = blit_view(4, 16, 3, 2, 4);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(64, 4, 16, 12, 2);
    blit_expect_memory("apart");

    blit_number();
    to = blit_view(2, 16, 5, 4, 2);
    from = blit_view(0, 16, 5, 4, 2);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(2, 0, 16, 10, 4);
    blit_expect_memory("a pixel to the right");

    blit_number();
    to = blit_view(0, 16, 5, 4, 2);
    from = blit_view(2, 16, 5, 4, 2);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(0, 2, 16, 10, 4);
    blit_expect_memory("a pixel to the left");

    blit_number();
    to = blit_view(16, 16, 4, 5, 3);
    from = blit_view(0, 16, 4, 5, 3);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(16, 0, 16, 12, 5);
    blit_expect_memory("a row down");

    blit_number();
    to = blit_view(0, 16, 4, 5, 3);
    from = blit_view(16, 16, 4, 5, 3);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(0, 16, 16, 12, 5);
    blit_expect_memory("a row up");

    blit_number();
    to = blit_view(13, 16, 7, 3, 1);
    from = blit_view(0, 16, 7, 3, 1);
    ddraw_blit_copy(&to, &from, NULL);
    blit_expect_move(13, 0, 16, 7, 3);
    blit_expect_memory("down and to the left");
}

static void test_stretch(void)
{
    static const uint8_t wider[6] = {0, 0, 1, 2, 2, 3};
    DdrawView to;
    DdrawView from;

    blit_number();
    to = blit_view(64, 8, 4, 4, 1);
    from = blit_view(0, 8, 2, 2, 1);
    ddraw_blit_stretch(&to, &from, NULL);
    for (uint32_t y = 0; y < 4; y++) {
        for (uint32_t x = 0; x < 4; x++) {
            blit_expected[64 + y * 8 + x] = (uint8_t) ((y / 2) * 8 + x / 2);
        }
    }
    blit_expect_memory("twice the size");

    blit_number();
    to = blit_view(64, 8, 2, 2, 2);
    from = blit_view(0, 16, 4, 4, 2);
    ddraw_blit_stretch(&to, &from, NULL);
    for (uint32_t y = 0; y < 2; y++) {
        for (uint32_t x = 0; x < 2; x++) {
            blit_expected[64 + y * 8 + x * 2] = (uint8_t) (y * 32 + x * 4);
            blit_expected[65 + y * 8 + x * 2] = (uint8_t) (y * 32 + x * 4 + 1);
        }
    }
    blit_expect_memory("half the size, every other pixel");

    blit_number();
    to = blit_view(64, 32, 6, 1, 3);
    from = blit_view(0, 32, 4, 1, 3);
    ddraw_blit_stretch(&to, &from, NULL);
    for (uint32_t x = 0; x < 6; x++) {
        for (uint32_t byte = 0; byte < 3; byte++) {
            blit_expected[64 + x * 3 + byte] = (uint8_t) (wider[x] * 3 + byte);
        }
    }
    blit_expect_memory("half as wide again, the nearest before");

    blit_number();
    to = blit_view(64, 8, 2, 1, 1);
    from = blit_view(0, 8, 3, 1, 1);
    ddraw_blit_stretch(&to, &from, NULL);
    blit_expected[64] = 0;
    blit_expected[65] = 1;
    blit_expect_memory("two thirds as wide");

    blit_number();
    to = blit_view(64, 8, 2, 4, 1);
    from = blit_view(0, 8, 4, 2, 1);
    ddraw_blit_stretch(&to, &from, NULL);
    for (uint32_t y = 0; y < 4; y++) {
        for (uint32_t x = 0; x < 2; x++) {
            blit_expected[64 + y * 8 + x] = (uint8_t) ((y / 2) * 8 + x * 2);
        }
    }
    blit_expect_memory("taller and narrower, each side by its own ratio");
}

static void test_keys(void)
{
    DdrawKey key;
    DdrawView to;
    DdrawView from;

    /* Source pixels 0x0100, 0x0302, 0x0504, 0x0706 against 16 bits' mask. */
    key.mask = 0xFFFFU;
    key.low = 0x0302U;
    key.high = 0x0302U;
    blit_number();
    to = blit_view(64, 8, 4, 1, 2);
    from = blit_view(0, 8, 4, 1, 2);
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(64, 0, 8, 8, 1);
    blit_expected[66] = 66;
    blit_expected[67] = 67;
    blit_expect_memory("one colour left out");

    key.low = 0x0302U;
    key.high = 0x0504U;
    blit_number();
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(64, 0, 8, 8, 1);
    for (uint32_t index = 66; index < 70; index++) {
        blit_expected[index] = (uint8_t) index;
    }
    blit_expect_memory("a range left out");

    key.low = 0x10302U;
    key.high = 0x10302U;
    blit_number();
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(64, 0, 8, 8, 1);
    blit_expect_memory("a key past the colour's bits takes nothing");

    /* The top byte of a 32-bit pixel is no colour's. */
    key.mask = 0x00FFFFFFU;
    key.low = 0x00060504U;
    key.high = 0x00060504U;
    blit_number();
    to = blit_view(64, 16, 2, 1, 4);
    from = blit_view(4, 16, 2, 1, 4);
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(64, 4, 16, 8, 1);
    for (uint32_t index = 64; index < 68; index++) {
        blit_expected[index] = (uint8_t) index;
    }
    blit_expect_memory("32 bits, its top byte left out");

    key.mask = 0x00FFFFFFU;
    key.low = 0x00050403U;
    key.high = 0x00050403U;
    blit_number();
    to = blit_view(64, 16, 3, 1, 3);
    from = blit_view(0, 16, 3, 1, 3);
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(64, 0, 16, 9, 1);
    for (uint32_t index = 67; index < 70; index++) {
        blit_expected[index] = (uint8_t) index;
    }
    blit_expect_memory("24 bits, three bytes a colour");

    key.mask = 0xFFU;
    key.low = 2;
    key.high = 2;
    blit_number();
    to = blit_view(64, 8, 4, 2, 1);
    from = blit_view(0, 8, 2, 1, 1);
    ddraw_blit_stretch(&to, &from, &key);
    blit_expected[64] = 0;
    blit_expected[65] = 0;
    blit_expected[66] = 1;
    blit_expected[67] = 1;
    blit_expected[72] = 0;
    blit_expected[73] = 0;
    blit_expected[74] = 1;
    blit_expected[75] = 1;
    blit_expect_memory("a stretch with a key no pixel has");

    key.low = 1;
    key.high = 1;
    blit_number();
    ddraw_blit_stretch(&to, &from, &key);
    blit_expected[64] = 0;
    blit_expected[65] = 0;
    blit_expected[72] = 0;
    blit_expected[73] = 0;
    blit_expect_memory("a stretch leaves the key's places alone");

    key.mask = 0xFFU;
    key.low = 4;
    key.high = 4;
    blit_number();
    to = blit_view(1, 8, 6, 2, 1);
    from = blit_view(0, 8, 6, 2, 1);
    ddraw_blit_copy(&to, &from, &key);
    blit_expect_move(1, 0, 8, 6, 2);
    blit_expected[5] = 5;
    blit_expect_memory("a keyed copy a pixel to the right");
}

void test_ddraw_blit(void)
{
    test_fill();
    test_copy();
    test_stretch();
    test_keys();
}
