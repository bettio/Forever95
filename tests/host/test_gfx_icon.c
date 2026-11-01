/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The system icons as the build converted them, and how one is drawn: its
 * opaque pixels in their colours, the ground through the rest, and nothing
 * outside the clip.
 */

#include "host_test.h"

#include "gui_paint.h"
#include "icon.h"

#define WIDTH 48
#define HEIGHT 40
#define LEFT 5
#define TOP 3
#define GROUND GFX_RGB(0xC0, 0xC0, 0xC0)

static uint32_t storage[WIDTH * HEIGHT];
static GfxSurface surface;

static void reset(void)
{
    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, WIDTH * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
    for (uint32_t index = 0; index < WIDTH * HEIGHT; index++) {
        storage[index] = gfx_surface_pack(&surface, GROUND);
    }
}

static uint32_t count_opaque(const GfxIcon *icon)
{
    uint32_t count = 0;
    uint32_t color;

    for (uint32_t y = 0; y < GFX_ICON_SIZE; y++) {
        for (uint32_t x = 0; x < GFX_ICON_SIZE; x++) {
            count += gfx_icon_pixel(icon, x, y, &color) ? 1 : 0;
        }
    }

    return count;
}

/* Every icon has a picture, with a transparent corner to show the box through. */
static void test_converted(void)
{
    uint32_t color;
    bool all = true;

    for (uint32_t id = 0; id < GfxIconCount; id++) {
        const GfxIcon *icon = gfx_icon_system((gfx_icon_id_t) id);
        uint32_t opaque = icon != NULL ? count_opaque(icon) : 0;

        all = all && icon != NULL && opaque > 100 && opaque < GFX_ICON_SIZE * GFX_ICON_SIZE &&
              !gfx_icon_pixel(icon, 0, 0, &color);
    }
    host_expect("every icon has a picture and a transparent corner", all);
    host_expect("past the last icon is none", gfx_icon_system(GfxIconCount) == NULL);
}

/* Runs tile each row exactly, whatever the picture. */
static void test_runs(void)
{
    bool tiled = true;

    for (uint32_t id = 0; id < GfxIconCount; id++) {
        const GfxIcon *icon = gfx_icon_system((gfx_icon_id_t) id);

        for (uint32_t y = 0; y < GFX_ICON_SIZE; y++) {
            uint32_t x = 0;

            while (x < GFX_ICON_SIZE) {
                uint32_t run = gfx_icon_run(icon, x, y);
                uint32_t first = icon->pixels[y * GFX_ICON_SIZE + x];

                for (uint32_t step = 0; step < run; step++) {
                    tiled = tiled && icon->pixels[y * GFX_ICON_SIZE + x + step] == first;
                }
                tiled = tiled && run > 0 &&
                        (x + run == GFX_ICON_SIZE ||
                         icon->pixels[y * GFX_ICON_SIZE + x + run] != first);
                x += run;
            }
            tiled = tiled && x == GFX_ICON_SIZE;
        }
    }
    host_expect("runs tile every row", tiled);
}

/* What is drawn is the icon pixel for pixel, and the ground where it is transparent. */
static void test_drawn(void)
{
    const GfxIcon *icon = gfx_icon_system(GfxIconExclamation);
    GuiRegion clip;
    bool exact = true;
    bool outside = true;

    reset();
    gui_region_init(&clip, (RECT) {0, 0, WIDTH, HEIGHT});
    gui_paint_icon(&surface, &clip, LEFT, TOP, icon);

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = 0; x < WIDTH; x++) {
            bool inside =
                x >= LEFT && x < LEFT + GFX_ICON_SIZE && y >= TOP && y < TOP + GFX_ICON_SIZE;
            uint32_t color;
            GfxColor read = gfx_surface_read(&surface, x, y);

            if (!inside) {
                outside = outside && read == GROUND;
            } else if (gfx_icon_pixel(icon, x - LEFT, y - TOP, &color)) {
                exact = exact && read == color;
            } else {
                exact = exact && read == GROUND;
            }
        }
    }
    host_expect("the icon is drawn pixel for pixel", exact);
    host_expect("nothing outside it changes", outside);

    reset();
    gui_region_init(&clip, (RECT) {0, 0, LEFT + 16, HEIGHT});
    gui_paint_icon(&surface, &clip, LEFT, TOP, icon);

    bool clipped = true;

    for (uint32_t y = 0; y < HEIGHT; y++) {
        for (uint32_t x = LEFT + 16; x < WIDTH; x++) {
            clipped = clipped && gfx_surface_read(&surface, x, y) == GROUND;
        }
    }
    host_expect("nothing past the clip is drawn", clipped);
}

void test_gfx_icon(void)
{
    test_converted();
    test_runs();
    test_drawn();
}
