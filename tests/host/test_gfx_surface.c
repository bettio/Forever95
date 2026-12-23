/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "surface.h"

#define WIDTH 4U
#define HEIGHT 3U

/* Three pixels of padding at the end of every row. */
#define PADDED_PITCH ((WIDTH + 3U) * GFX_BYTES_PER_PIXEL)

#define SENTINEL 0xA5A5A5A5U

static uint32_t storage[(WIDTH + 3U) * HEIGHT];

static const GfxFormat bgr = {
    .bits_per_pixel = 32,
    .red = {0, 8},
    .green = {8, 8},
    .blue = {16, 8},
};

static void fill_sentinel(void)
{
    for (uint32_t i = 0; i < sizeof(storage) / sizeof(storage[0]); i++) {
        storage[i] = SENTINEL;
    }
}

static void test_xrgb_packing(void)
{
    GfxSurface surface;

    host_expect("xrgb accepted",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                                 gfx_format_xrgb8888()) == GfxSurfaceOk);
    host_expect_u32("xrgb packs as is", gfx_surface_pack(&surface, GFX_RGB(0x12, 0x34, 0x56)),
                    0x00123456);
    host_expect_u32("xrgb stores no top byte", gfx_surface_pack(&surface, 0xFF123456), 0x00123456);
    host_expect_u32("xrgb unpacks as is", gfx_surface_unpack(&surface, 0x00ABCDEF), 0x00ABCDEF);
    host_expect_u32("xrgb ignores the top byte", gfx_surface_unpack(&surface, 0xFF000001),
                    0x00000001);
    host_expect_u32("xrgb size", gfx_surface_size(&surface), WIDTH * HEIGHT * 4);
}

static void test_bgr_packing(void)
{
    GfxSurface surface;

    host_expect("bgr accepted",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                                 &bgr) == GfxSurfaceOk);
    host_expect_u32("bgr swaps red and blue", gfx_surface_pack(&surface, GFX_RGB(0x12, 0x34, 0x56)),
                    0x00563412);
    host_expect_u32("bgr unpacks to canonical", gfx_surface_unpack(&surface, 0x00563412),
                    0x00123456);
}

static void test_narrow_channels(void)
{
    /* RGB565 held in 32 bits: only the layout is exotic, not the depth. */
    static const GfxFormat narrow = {
        .bits_per_pixel = 32,
        .red = {11, 5},
        .green = {5, 6},
        .blue = {0, 5},
    };
    GfxSurface surface;

    host_expect("narrow channels accepted",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                                 &narrow) == GfxSurfaceOk);
    host_expect_u32("white packs to every bit", gfx_surface_pack(&surface, GFX_RGB(255, 255, 255)),
                    0xFFFF);
    host_expect_u32("full intensity stays full", gfx_surface_unpack(&surface, 0xFFFF), 0x00FFFFFF);
    host_expect_u32("top bits kept", gfx_surface_pack(&surface, GFX_RGB(0x80, 0x40, 0x08)),
                    (0x10U << 11) | (0x10U << 5) | 0x01U);
    host_expect_u32("widened by repetition", gfx_surface_unpack(&surface, 0x10U << 11),
                    GFX_RGB(0x84, 0, 0));

    /* The desktop's own layout but for blue, which has a bit less. */
    static const GfxFormat almost = {
        .bits_per_pixel = 32,
        .red = {16, 8},
        .green = {8, 8},
        .blue = {0, 7},
    };

    (void) gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL, &almost);
    host_expect_u32("a narrow blue beside whole channels",
                    gfx_surface_pack(&surface, GFX_RGB(0x12, 0x34, 0x56)), 0x0012342B);
}

static void test_padded_pitch(void)
{
    GfxSurface surface;

    fill_sentinel();

    host_expect("padded pitch accepted",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, PADDED_PITCH,
                                 gfx_format_xrgb8888()) == GfxSurfaceOk);

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = 0; x < WIDTH; x++) {
            gfx_surface_row(&surface, y)[x] = gfx_surface_pack(&surface, GFX_RGB(x, y, 1));
        }
    }

    bool rows_placed = true;
    bool padding_untouched = true;

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = 0; x < WIDTH + 3U; x++) {
            uint32_t stored = storage[y * (WIDTH + 3U) + x];
            if (x < WIDTH) {
                rows_placed = rows_placed && stored == GFX_RGB(x, y, 1);
            } else {
                padding_untouched = padding_untouched && stored == SENTINEL;
            }
        }
    }

    host_expect("each row starts one pitch after the last", rows_placed);
    host_expect("padding untouched", padding_untouched);
    host_expect_u32("read back through the pitch", gfx_surface_read(&surface, 3, 2),
                    GFX_RGB(3, 2, 1));
    host_expect_u32("size includes padding", gfx_surface_size(&surface), PADDED_PITCH * HEIGHT);
}

static gfx_surface_result_t init_with(const GfxFormat *format)
{
    GfxSurface surface;

    return gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL, format);
}

static void test_refusals(void)
{
    GfxSurface surface = {0};
    const GfxFormat *xrgb = gfx_format_xrgb8888();

    host_expect("no pixels",
                gfx_surface_init(&surface, NULL, WIDTH, HEIGHT, 16, xrgb) == GfxSurfaceNoPixels);
    host_expect("no width",
                gfx_surface_init(&surface, storage, 0, HEIGHT, 16, xrgb) == GfxSurfaceEmpty);
    host_expect("no height",
                gfx_surface_init(&surface, storage, WIDTH, 0, 16, xrgb) == GfxSurfaceEmpty);
    host_expect("pitch short of the width",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * 4 - 4, xrgb) ==
                    GfxSurfacePitchTooSmall);
    host_expect("pitch between pixels",
                gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * 4 + 2, xrgb) ==
                    GfxSurfaceMisaligned);
    host_expect("pixels between words", gfx_surface_init(&surface, (uint8_t *) storage + 1, WIDTH,
                                                         HEIGHT, 16, xrgb) == GfxSurfaceMisaligned);
    host_expect("span past 4 GiB", gfx_surface_init(&surface, storage, 0x10000, 0x10000, 0x40000,
                                                    xrgb) == GfxSurfaceTooLarge);
    host_expect("a refusal writes nothing", surface.pixels == NULL);
    host_expect("layout alone accepted",
                gfx_surface_check_layout(640, 480, 2560, xrgb) == GfxSurfaceOk);
    host_expect("layout alone refused",
                gfx_surface_check_layout(0x10000, 0x10000, 0x40000, xrgb) == GfxSurfaceTooLarge);

    GfxFormat format = *xrgb;
    format.bits_per_pixel = 24;
    host_expect("24 bpp refused", init_with(&format) == GfxSurfaceUnsupportedDepth);

    format = *xrgb;
    format.bits_per_pixel = 16;
    host_expect("16 bpp refused", init_with(&format) == GfxSurfaceUnsupportedDepth);

    format = *xrgb;
    format.green.bits = 0;
    host_expect("empty channel refused", init_with(&format) == GfxSurfaceBadChannel);

    format = *xrgb;
    format.blue.bits = 9;
    host_expect("wide channel refused", init_with(&format) == GfxSurfaceBadChannel);

    format = *xrgb;
    format.red.shift = 28;
    host_expect("channel past the pixel refused", init_with(&format) == GfxSurfaceBadChannel);

    format = *xrgb;
    format.green.shift = 12;
    host_expect("overlapping channels refused",
                init_with(&format) == GfxSurfaceOverlappingChannels);

    host_expect_string("reason named", gfx_surface_result_name(GfxSurfaceUnsupportedDepth),
                       "unsupported_depth");
}

void test_gfx_surface(void)
{
    test_xrgb_packing();
    test_bgr_packing();
    test_narrow_channels();
    test_padded_pitch();
    test_refusals();
}
