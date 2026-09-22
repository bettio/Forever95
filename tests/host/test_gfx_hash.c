/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "draw.h"
#include "hash.h"

#include <string.h>

#define PADDING 5U
#define SENTINEL 0xA5A5A5A5U

/*
 * The image the host would hash from a screenshot: its PPM pixel data is
 * 11 22 33 00 00 00 FF FF FF / 01 02 03 04 05 06 07 08 09, and Python's
 * hashlib gives the digest below for those 18 bytes.
 */
#define SMALL_WIDTH 3U
#define SMALL_HEIGHT 2U
#define SMALL_HEX "2901bc268b2dce8eb092601b99d0efc92ce60151c42f4455bf5e0bb55972e700"

static const GfxColor small_image[SMALL_HEIGHT][SMALL_WIDTH] = {
    {GFX_RGB(0x11, 0x22, 0x33), GFX_RGB(0, 0, 0), GFX_RGB(0xFF, 0xFF, 0xFF)},
    {GFX_RGB(1, 2, 3), GFX_RGB(4, 5, 6), GFX_RGB(7, 8, 9)},
};

static const GfxFormat bgrx = {
    .bits_per_pixel = 32,
    .red = {8, 8},
    .green = {16, 8},
    .blue = {24, 8},
};

static void paint_small(GfxSurface *surface)
{
    for (uint32_t y = 0; y < SMALL_HEIGHT; y++) {
        for (uint32_t x = 0; x < SMALL_WIDTH; x++) {
            GfxRect pixel = gfx_rect((int32_t) x, (int32_t) y, (int32_t) x + 1, (int32_t) y + 1);
            gfx_fill_rect(surface, NULL, pixel, small_image[y][x]);
        }
    }
}

static void hex_of(const GfxSurface *surface, char hex[SHA256_HEX_SIZE])
{
    uint8_t digest[SHA256_DIGEST_SIZE];

    gfx_surface_hash(surface, digest);
    sha256_to_hex(digest, hex);
}

static void test_matches_ppm_bytes(void)
{
    static uint32_t tight[SMALL_WIDTH * SMALL_HEIGHT];
    static uint32_t padded[(SMALL_WIDTH + PADDING) * SMALL_HEIGHT];
    static uint32_t swapped[SMALL_WIDTH * SMALL_HEIGHT];
    GfxSurface surface;
    char hex[SHA256_HEX_SIZE];

    gfx_surface_init(&surface, tight, SMALL_WIDTH, SMALL_HEIGHT, SMALL_WIDTH * 4,
                     gfx_format_xrgb8888());
    paint_small(&surface);
    hex_of(&surface, hex);
    host_expect_string("xrgb hashes as its ppm bytes", hex, SMALL_HEX);

    for (uint32_t i = 0; i < sizeof(padded) / sizeof(padded[0]); i++) {
        padded[i] = SENTINEL;
    }
    gfx_surface_init(&surface, padded, SMALL_WIDTH, SMALL_HEIGHT, (SMALL_WIDTH + PADDING) * 4,
                     gfx_format_xrgb8888());
    paint_small(&surface);
    hex_of(&surface, hex);
    host_expect_string("padding never hashed", hex, SMALL_HEX);

    gfx_surface_init(&surface, swapped, SMALL_WIDTH, SMALL_HEIGHT, SMALL_WIDTH * 4, &bgrx);
    paint_small(&surface);
    hex_of(&surface, hex);
    host_expect_string("channel order never hashed", hex, SMALL_HEX);
    host_expect("stored differently", swapped[0] != tight[0]);
}

static void test_one_pixel_changes_it(void)
{
    static uint32_t pixels[SMALL_WIDTH * SMALL_HEIGHT];
    GfxSurface surface;
    char hex[SHA256_HEX_SIZE];

    gfx_surface_init(&surface, pixels, SMALL_WIDTH, SMALL_HEIGHT, SMALL_WIDTH * 4,
                     gfx_format_xrgb8888());
    paint_small(&surface);
    gfx_fill_rect(&surface, NULL, gfx_rect(2, 1, 3, 2), GFX_RGB(7, 8, 8));
    hex_of(&surface, hex);
    host_expect("one bit of one pixel changes it",
                hex[0] != SMALL_HEX[0] || hex[1] != SMALL_HEX[1]);
}

/* Wider than one conversion chunk, so rows are hashed in several pieces. */
static void test_wide_rows(void)
{
    static uint32_t pixels[100];
    GfxSurface surface;
    char hex[SHA256_HEX_SIZE];

    gfx_surface_init(&surface, pixels, 100, 1, 400, gfx_format_xrgb8888());
    for (int32_t x = 0; x < 100; x++) {
        gfx_fill_rect(&surface, NULL, gfx_rect(x, 0, x + 1, 1),
                      GFX_RGB((uint32_t) x, (uint32_t) x + 1, (uint32_t) x + 2));
    }
    hex_of(&surface, hex);

    host_expect_string("chunked rows", hex,
                       "ce62089cad006caf6822e2af5487f94f15ab0f954c872281386b50c5a9f471bc");
}

void test_gfx_hash(void)
{
    test_matches_ppm_bytes();
    test_one_pixel_changes_it();
    test_wide_rows();
}
