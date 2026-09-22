/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "draw.h"

#include <stdio.h>

#define WIDTH 16
#define HEIGHT 12

/* Rows carry two pixels of padding, which nothing may ever write. */
#define STRIDE (WIDTH + 2)

#define SENTINEL 0xA5A5A5A5U
#define COLOR GFX_RGB(0x11, 0x22, 0x33)
#define OTHER GFX_RGB(0x80, 0x80, 0x80)

static uint32_t storage[STRIDE * HEIGHT];
static GfxSurface surface;

static void reset(void)
{
    for (uint32_t i = 0; i < STRIDE * HEIGHT; i++) {
        storage[i] = SENTINEL;
    }

    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, STRIDE * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
}

static bool inside(GfxRect rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/*
 * The model is written independently of draw.c: every word of the buffer,
 * padding included, is either in the expected area or still the sentinel.
 */
static void expect_exactly(const char *what, GfxRect area)
{
    int32_t wrong = 0;
    int32_t first_x = -1;
    int32_t first_y = -1;

    for (int32_t y = 0; y < HEIGHT; y++) {
        for (int32_t x = 0; x < STRIDE; x++) {
            bool drawn = x < WIDTH && inside(area, x, y);
            uint32_t expected = drawn ? COLOR : SENTINEL;
            if (storage[y * STRIDE + x] != expected) {
                if (wrong == 0) {
                    first_x = x;
                    first_y = y;
                }
                wrong++;
            }
        }
    }

    if (wrong != 0) {
        printf("  %s: %d words wrong, first at (%d, %d)\n", what, (int) wrong, (int) first_x,
               (int) first_y);
    }

    host_expect(what, wrong == 0);
}

static void expect_untouched(const char *what)
{
    expect_exactly(what, gfx_rect(0, 0, 0, 0));
}

static void test_rect_ops(void)
{
    GfxRect a = gfx_rect(0, 0, 10, 10);
    GfxRect b = gfx_rect(5, 3, 20, 8);
    GfxRect shared = gfx_rect_intersect(a, b);

    host_expect("shared left", shared.left == 5 && shared.top == 3);
    host_expect("shared right", shared.right == 10 && shared.bottom == 8);
    host_expect("touching edges share nothing",
                gfx_rect_is_empty(gfx_rect_intersect(a, gfx_rect(10, 0, 12, 10))));
    host_expect("inverted is empty", gfx_rect_is_empty(gfx_rect(5, 5, 4, 6)));
    host_expect("zero width is empty", gfx_rect_is_empty(gfx_rect(5, 5, 5, 6)));
    host_expect("one pixel is not empty", !gfx_rect_is_empty(gfx_rect(5, 5, 6, 6)));

    reset();
    GfxRect bounds = gfx_surface_bounds(&surface);
    host_expect("bounds", bounds.left == 0 && bounds.top == 0 && bounds.right == WIDTH &&
                              bounds.bottom == HEIGHT);
}

static void test_fill_inside(void)
{
    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(2, 3, 7, 5), COLOR);
    expect_exactly("fill inside", gfx_rect(2, 3, 7, 5));

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, WIDTH, HEIGHT), COLOR);
    expect_exactly("fill whole surface", gfx_rect(0, 0, WIDTH, HEIGHT));

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(4, 4, 5, 5), COLOR);
    expect_exactly("fill one pixel", gfx_rect(4, 4, 5, 5));
}

static void test_fill_surface_edges(void)
{
    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(-5, -5, 3, 2), COLOR);
    expect_exactly("off the top left", gfx_rect(0, 0, 3, 2));

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(12, 9, 40, 40), COLOR);
    expect_exactly("off the bottom right", gfx_rect(12, 9, WIDTH, HEIGHT));

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(INT32_MIN, INT32_MIN, INT32_MAX, INT32_MAX), COLOR);
    expect_exactly("the whole plane", gfx_rect(0, 0, WIDTH, HEIGHT));

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(WIDTH, 0, WIDTH + 4, HEIGHT), COLOR);
    expect_untouched("just right of the surface");

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(0, HEIGHT, WIDTH, HEIGHT + 1), COLOR);
    expect_untouched("just below the surface");

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(-4, 0, 0, HEIGHT), COLOR);
    expect_untouched("just left of the surface");

    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(8, 8, 3, 10), COLOR);
    expect_untouched("inverted");
}

static void test_fill_clip_edges(void)
{
    GfxRect clip = gfx_rect(3, 2, 9, 7);

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(0, 0, WIDTH, HEIGHT), COLOR);
    expect_exactly("clipped to the clip", clip);

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(1, 4, 5, 6), COLOR);
    expect_exactly("clip left", gfx_rect(3, 4, 5, 6));

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(4, 0, 6, 3), COLOR);
    expect_exactly("clip top", gfx_rect(4, 2, 6, 3));

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(8, 3, 12, 4), COLOR);
    expect_exactly("clip right", gfx_rect(8, 3, 9, 4));

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(4, 6, 5, 11), COLOR);
    expect_exactly("clip bottom", gfx_rect(4, 6, 5, 7));

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(9, 2, 12, 7), COLOR);
    expect_untouched("just right of the clip");

    reset();
    gfx_fill_rect(&surface, &clip, gfx_rect(3, 7, 9, 9), COLOR);
    expect_untouched("just below the clip");

    GfxRect wide = gfx_rect(-10, -10, 100, 100);
    reset();
    gfx_fill_rect(&surface, &wide, gfx_rect(-1, -1, 100, 100), COLOR);
    expect_exactly("a clip past the surface", gfx_rect(0, 0, WIDTH, HEIGHT));

    GfxRect empty = gfx_rect(5, 5, 5, 5);
    reset();
    gfx_fill_rect(&surface, &empty, gfx_rect(0, 0, WIDTH, HEIGHT), COLOR);
    expect_untouched("an empty clip");
}

static void test_lines(void)
{
    reset();
    gfx_draw_hline(&surface, NULL, -3, 6, 4, COLOR);
    expect_exactly("hline", gfx_rect(0, 4, 6, 5));

    reset();
    gfx_draw_vline(&surface, NULL, 15, 8, 30, COLOR);
    expect_exactly("vline", gfx_rect(15, 8, 16, HEIGHT));

    reset();
    gfx_draw_hline(&surface, NULL, 0, WIDTH, INT32_MAX, COLOR);
    gfx_draw_vline(&surface, NULL, INT32_MAX, 0, HEIGHT, COLOR);
    gfx_draw_hline(&surface, NULL, 0, WIDTH, -1, COLOR);
    expect_untouched("lines off the surface");
}

static void test_frame(void)
{
    reset();
    gfx_frame_rect(&surface, NULL, gfx_rect(2, 2, 6, 5), COLOR);

    bool border = true;
    for (int32_t y = 0; y < HEIGHT; y++) {
        for (int32_t x = 0; x < STRIDE; x++) {
            bool on_edge = x < WIDTH && inside(gfx_rect(2, 2, 6, 5), x, y) &&
                           !inside(gfx_rect(3, 3, 5, 4), x, y);
            border = border && storage[y * STRIDE + x] == (on_edge ? COLOR : SENTINEL);
        }
    }
    host_expect("frame is the border only", border);

    reset();
    gfx_frame_rect(&surface, NULL, gfx_rect(4, 4, 5, 5), COLOR);
    expect_exactly("frame of one pixel", gfx_rect(4, 4, 5, 5));

    reset();
    gfx_frame_rect(&surface, NULL, gfx_rect(4, 4, 6, 6), COLOR);
    expect_exactly("frame of two by two", gfx_rect(4, 4, 6, 6));

    GfxRect clip = gfx_rect(0, 0, 4, HEIGHT);
    reset();
    gfx_frame_rect(&surface, &clip, gfx_rect(2, 1, 10, 3), COLOR);
    expect_exactly("clipped frame", gfx_rect(2, 1, 4, 3));

    reset();
    gfx_frame_rect(&surface, NULL, gfx_rect(6, 6, 2, 2), COLOR);
    expect_untouched("inverted frame");
}

static void test_overdraw(void)
{
    reset();
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 8, 8), OTHER);
    gfx_fill_rect(&surface, NULL, gfx_rect(4, 4, 12, 12), COLOR);

    host_expect_u32("the first survives where uncovered", gfx_surface_read(&surface, 3, 3), OTHER);
    host_expect_u32("the second wins where they overlap", gfx_surface_read(&surface, 4, 4), COLOR);
    host_expect_u32("the second alone", gfx_surface_read(&surface, 11, 11), COLOR);
}

void test_gfx_draw(void)
{
    test_rect_ops();
    test_fill_inside();
    test_fill_surface_edges();
    test_fill_clip_edges();
    test_lines();
    test_frame();
    test_overdraw();
}
