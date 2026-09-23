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

/* The arrow is drawn at its hot spot and hiding it gives back exactly what was there. */
static void test_show_hide(void)
{
    GfxCursor cursor;

    reset();
    gfx_cursor_init(&cursor, gfx_cursor_arrow());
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
    gfx_cursor_init(&cursor, gfx_cursor_arrow());
    gfx_cursor_show(&cursor, &surface, WIDTH - 1, HEIGHT - 1);
    host_expect("the tip at the corner",
                gfx_surface_read(&surface, WIDTH - 1, HEIGHT - 1) == GFX_RGB(0, 0, 0));
    gfx_cursor_hide(&cursor, &surface);
    host_expect("and put back", untouched());
}

void test_gfx_cursor(void)
{
    test_show_hide();
    test_edge();
}
