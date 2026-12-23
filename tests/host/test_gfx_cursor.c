/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "cursor.h"

#define WIDTH 40
#define HEIGHT 30
#define GROUND GFX_RGB(0x00, 0x80, 0x80)

static uint32_t storage[WIDTH * HEIGHT];
static GfxSurface surface;

static void reset(void)
{
    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
    for (uint32_t index = 0; index < WIDTH * HEIGHT; index++) {
        storage[index] = gfx_surface_pack(&surface, GROUND);
    }
    /* One pixel that is not the ground, so a restore of the wrong pixel shows. */
    storage[6 * WIDTH + 6] = gfx_surface_pack(&surface, GFX_RGB(0x12, 0x34, 0x56));
}

static bool untouched(void)
{
    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = 0; x < WIDTH; x++) {
            GfxColor expected = x == 6 && y == 6 ? GFX_RGB(0x12, 0x34, 0x56) : GROUND;

            if (gfx_surface_read(&surface, x, y) != expected) {
                return false;
            }
        }
    }

    return true;
}

/* The arrow is drawn at its hot spot, its tip, and hiding it gives back exactly what was there. */
static void test_show_hide(void)
{
    GfxCursor cursor;

    reset();
    gfx_cursor_init(&cursor, gfx_cursor_system(GfxCursorArrow));
    host_expect("hidden at first", !cursor.shown);

    gfx_cursor_show(&cursor, &surface, 5, 4);
    host_expect("the tip is black", gfx_surface_read(&surface, 5, 4) == GFX_RGB(0, 0, 0));
    host_expect("the body white", gfx_surface_read(&surface, 6, 6) == GFX_RGB(0xFF, 0xFF, 0xFF));
    host_expect("what is outside the arrow stays", gfx_surface_read(&surface, 16, 4) == GROUND);
    host_expect("it covers where it is", gfx_cursor_covers(&cursor, gfx_rect(10, 10, 11, 11)) &&
                                             !gfx_cursor_covers(&cursor, gfx_rect(20, 0, 30, 30)));

    gfx_cursor_show(&cursor, &surface, 20, 20);
    host_expect("showing it twice leaves it where it was",
                cursor.x == 5 && gfx_surface_read(&surface, 20, 20) == GROUND);

    gfx_cursor_hide(&cursor, &surface);
    host_expect("hidden, the surface is as it was", untouched());
    host_expect("and it covers nothing", !gfx_cursor_covers(&cursor, gfx_rect(0, 0, 40, 30)));

    gfx_cursor_hide(&cursor, &surface);
    host_expect("hiding it twice changes nothing", untouched());
}

/* At the screen's edge the arrow is cut, and nothing past the edge is touched. */
static void test_edge(void)
{
    GfxCursor cursor;

    reset();
    gfx_cursor_init(&cursor, gfx_cursor_system(GfxCursorArrow));
    gfx_cursor_show(&cursor, &surface, WIDTH - 1, HEIGHT - 1);
    host_expect("the tip at the corner",
                gfx_surface_read(&surface, WIDTH - 1, HEIGHT - 1) == GFX_RGB(0, 0, 0));
    gfx_cursor_hide(&cursor, &surface);
    host_expect("and put back", untouched());
}

/*
 * A cursor whose hot spot is not its corner is drawn around it, and one that
 * inverts turns what is under it into its opposite, which hiding puts back.
 */
static void test_hot_spot_and_inversion(void)
{
    GfxCursor cursor;
    const GfxIconImage *cross = gfx_cursor_system(GfxCursorCross);
    bool inverted = false;

    reset();
    gfx_cursor_init(&cursor, cross);
    gfx_cursor_show(&cursor, &surface, 20, 15);

    int32_t left = 20 - cross->hot_x;
    int32_t top = 15 - cross->hot_y;

    for (uint32_t y = 0; y < 32 && !inverted; y++) {
        for (uint32_t x = 0; x < 32 && !inverted; x++) {
            int32_t at_x = left + (int32_t) x;
            int32_t at_y = top + (int32_t) y;

            if (gfx_icon_masked(cross, x, y) && gfx_icon_xor(cross, x, y) != 0 && at_x >= 0 &&
                at_y >= 0 && at_x < WIDTH && at_y < HEIGHT && (at_x != 6 || at_y != 6)) {
                inverted = gfx_surface_read(&surface, (uint32_t) at_x, (uint32_t) at_y) ==
                           (GROUND ^ GFX_RGB(0xFF, 0xFF, 0xFF));
            }
        }
    }
    host_expect("the cross inverts the ground, around its hot spot", inverted);
    gfx_cursor_hide(&cursor, &surface);
    host_expect("and hiding it puts it back", untouched());

    gfx_cursor_set(&cursor, gfx_cursor_system(GfxCursorArrow));
    host_expect("a hidden cursor takes another picture",
                cursor.image == gfx_cursor_system(GfxCursorArrow));
    gfx_cursor_show(&cursor, &surface, 5, 4);
    gfx_cursor_set(&cursor, cross);
    host_expect("a shown one keeps its picture", cursor.image == gfx_cursor_system(GfxCursorArrow));
    gfx_cursor_hide(&cursor, &surface);
    host_expect("put back", untouched());
}

/*
 * A cursor knows which part of its picture draws anything, for every time it
 * is shown: another picture brings its own, or it would be cut to the last
 * one's.
 */
static void test_another_picture(void)
{
    static uint32_t inverting[GFX_CURSOR_SIDE * GFX_CURSOR_SIDE];
    static uint8_t mask[GFX_CURSOR_SIDE * GFX_CURSOR_SIDE / 8];
    GfxCursor cursor;
    uint32_t corners = 0;

    for (uint32_t index = 0; index < GFX_CURSOR_SIDE * GFX_CURSOR_SIDE; index++) {
        inverting[index] = GFX_RGB(0xFF, 0xFF, 0xFF);
        mask[index / 8U] = 0xFF;
    }

    const GfxIconImage whole = {
        .width = GFX_CURSOR_SIDE, .height = GFX_CURSOR_SIDE, .mask = mask, .color = inverting};

    reset();
    gfx_cursor_init(&cursor, gfx_cursor_system(GfxCursorArrow));
    gfx_cursor_set(&cursor, &whole);
    gfx_cursor_show(&cursor, &surface, 8, 0);
    corners += gfx_surface_read(&surface, 8, 0) != GROUND;
    corners += gfx_surface_read(&surface, WIDTH - 1, 0) != GROUND;
    corners += gfx_surface_read(&surface, 8, HEIGHT - 1) != GROUND;
    corners += gfx_surface_read(&surface, WIDTH - 1, HEIGHT - 1) != GROUND;
    host_expect_u32("corners of a picture bigger than the last one", corners, 4);
    gfx_cursor_hide(&cursor, &surface);
    host_expect("all of it put back", untouched());

    gfx_cursor_set(&cursor, gfx_cursor_system(GfxCursorArrow));
    gfx_cursor_show(&cursor, &surface, 8, 0);
    host_expect("a smaller one covers no more than itself",
                !gfx_cursor_covers(&cursor, gfx_rect(WIDTH - 4, 0, WIDTH, HEIGHT)));
    gfx_cursor_hide(&cursor, &surface);

    /* The last pixel of the last row alone, on the surface with the picture's top above it. */
    for (uint32_t index = 0; index < GFX_CURSOR_SIDE * GFX_CURSOR_SIDE - 1U; index++) {
        inverting[index] = 0;
    }
    gfx_cursor_set(&cursor, &whole);
    gfx_cursor_show(&cursor, &surface, 0, -4);
    host_expect("one whose last pixel alone draws",
                gfx_surface_read(&surface, GFX_CURSOR_SIDE - 1, GFX_CURSOR_SIDE - 5) ==
                        (GROUND ^ GFX_RGB(0xFF, 0xFF, 0xFF)) &&
                    !gfx_cursor_covers(&cursor, gfx_rect(0, 0, GFX_CURSOR_SIDE - 1, HEIGHT)));
    gfx_cursor_hide(&cursor, &surface);
    host_expect("and it is put back", untouched());
}

void test_gfx_cursor(void)
{
    test_another_picture();
    test_show_hide();
    test_edge();
    test_hot_spot_and_inversion();
}
