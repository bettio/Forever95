/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gfx_scene.h"

#include <stddef.h>
#include <stdint.h>

#include "draw.h"
#include "text.h"

/* The sixteen colours of the Windows 95 default palette. */
#define BLACK GFX_RGB(0x00, 0x00, 0x00)
#define MAROON GFX_RGB(0x80, 0x00, 0x00)
#define GREEN GFX_RGB(0x00, 0x80, 0x00)
#define OLIVE GFX_RGB(0x80, 0x80, 0x00)
#define NAVY GFX_RGB(0x00, 0x00, 0x80)
#define PURPLE GFX_RGB(0x80, 0x00, 0x80)
#define TEAL GFX_RGB(0x00, 0x80, 0x80)
#define SILVER GFX_RGB(0xC0, 0xC0, 0xC0)
#define GRAY GFX_RGB(0x80, 0x80, 0x80)
#define RED GFX_RGB(0xFF, 0x00, 0x00)
#define LIME GFX_RGB(0x00, 0xFF, 0x00)
#define YELLOW GFX_RGB(0xFF, 0xFF, 0x00)
#define BLUE GFX_RGB(0x00, 0x00, 0xFF)
#define FUCHSIA GFX_RGB(0xFF, 0x00, 0xFF)
#define AQUA GFX_RGB(0x00, 0xFF, 0xFF)
#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)

static const GfxColor palette[16] = {BLACK, MAROON, GREEN, OLIVE,  NAVY, PURPLE,  TEAL, SILVER,
                                     GRAY,  RED,    LIME,  YELLOW, BLUE, FUCHSIA, AQUA, WHITE};

#define SWATCH_LEFT 8
#define SWATCH_TOP 8
#define SWATCH_SIZE 32
#define SWATCH_STEP 38

#define WINDOW_LEFT 40
#define WINDOW_TOP 60
#define WINDOW_RIGHT 360
#define WINDOW_BOTTOM 300

#define GLYPH_X 48
#define GLYPH_Y 160

#define CLIP_LEFT 400
#define CLIP_TOP 320
#define CLIP_RIGHT 560
#define CLIP_BOTTOM 400

#define TEXT_CLIP_LEFT 48
#define TEXT_CLIP_TOP 140
#define TEXT_CLIP_RIGHT 120
#define TEXT_CLIP_BOTTOM 150

static uint32_t length_of(const char *text)
{
    uint32_t length = 0;

    while (text[length] != '\0') {
        length++;
    }

    return length;
}

static void draw_line(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                      const char *text, GfxColor ink, const GfxColor *paper)
{
    GfxFace face = gfx_face_plain(gfx_font_system());

    gfx_draw_text(surface, clip, x, y, &face, text, length_of(text), NULL, ink, paper);
}

/* A raised Windows 95 window edge: light outside top left, dark bottom right. */
static void draw_window(GfxSurface *surface)
{
    GfxRect outer = gfx_rect(WINDOW_LEFT, WINDOW_TOP, WINDOW_RIGHT, WINDOW_BOTTOM);
    GfxColor white = WHITE;

    gfx_fill_rect(surface, NULL, outer, SILVER);
    gfx_draw_hline(surface, NULL, outer.left, outer.right, outer.top, SILVER);
    gfx_draw_vline(surface, NULL, outer.left, outer.top, outer.bottom, SILVER);
    gfx_draw_hline(surface, NULL, outer.left, outer.right, outer.bottom - 1, BLACK);
    gfx_draw_vline(surface, NULL, outer.right - 1, outer.top, outer.bottom, BLACK);
    gfx_draw_hline(surface, NULL, outer.left + 1, outer.right - 1, outer.top + 1, WHITE);
    gfx_draw_vline(surface, NULL, outer.left + 1, outer.top + 1, outer.bottom - 1, WHITE);
    gfx_draw_hline(surface, NULL, outer.left + 1, outer.right - 1, outer.bottom - 2, GRAY);
    gfx_draw_vline(surface, NULL, outer.right - 2, outer.top + 1, outer.bottom - 1, GRAY);

    gfx_fill_rect(surface, NULL, gfx_rect(outer.left + 3, outer.top + 3, outer.right - 3, 81),
                  NAVY);
    draw_line(surface, NULL, outer.left + 6, outer.top + 6, "Forever95", WHITE, NULL);

    GfxRect client = gfx_rect(outer.left + 3, 84, outer.right - 3, outer.bottom - 3);
    gfx_fill_rect(surface, NULL, client, WHITE);
    draw_line(surface, &client, 48, 90, "The quick brown fox jumps over the lazy dog.", BLACK,
              &white);
    draw_line(surface, &client, 48, 104, "0123456789 !\"#$%&'()*+,-./:;<=>?@[\\]^_`{|}~", BLACK,
              &white);
    draw_line(surface, &client, 48, 118, "Caf\xE9 \xC5ngstr\xF6m \xA9 1995 \x80\x81\x7F", NAVY,
              &white);

    GfxRect text_clip = gfx_rect(TEXT_CLIP_LEFT, TEXT_CLIP_TOP, TEXT_CLIP_RIGHT, TEXT_CLIP_BOTTOM);
    GfxColor yellow = YELLOW;
    draw_line(surface, &text_clip, 44, 136, "CLIPPED TEXT RUNS PAST ITS CLIP", MAROON, &yellow);

    draw_line(surface, &client, GLYPH_X, GLYPH_Y, "A", BLACK, &white);

    /* Text running off the window's client area on the right. */
    draw_line(surface, &client, 300, 200, "cut at the edge", GREEN, NULL);
}

void gfx_scene_draw_primitives(GfxSurface *surface)
{
    gfx_fill_rect(surface, NULL, gfx_surface_bounds(surface), TEAL);

    for (int32_t i = 0; i < 16; i++) {
        int32_t left = SWATCH_LEFT + i * SWATCH_STEP;
        gfx_fill_rect(surface, NULL,
                      gfx_rect(left, SWATCH_TOP, left + SWATCH_SIZE, SWATCH_TOP + SWATCH_SIZE),
                      palette[i]);
    }

    draw_window(surface);

    gfx_fill_rect(surface, NULL, gfx_rect(400, 80, 520, 200), RED);
    gfx_fill_rect(surface, NULL, gfx_rect(460, 140, 580, 260), LIME);
    gfx_fill_rect(surface, NULL, gfx_rect(430, 170, 550, 290), BLUE);

    /* Cut by every edge of the surface. */
    gfx_fill_rect(surface, NULL, gfx_rect(-20, -20, 20, 6), MAROON);
    gfx_fill_rect(surface, NULL, gfx_rect(620, 460, 700, 520), PURPLE);
    gfx_frame_rect(surface, NULL, gfx_rect(600, -10, 660, 30), YELLOW);
    gfx_draw_hline(surface, NULL, INT32_MIN, INT32_MAX, 470, OLIVE);
    gfx_draw_vline(surface, NULL, 630, -100, 1000, FUCHSIA);

    /* A fill far larger than its clip, framed just outside the clip. */
    GfxRect clip = gfx_rect(CLIP_LEFT, CLIP_TOP, CLIP_RIGHT, CLIP_BOTTOM);
    gfx_frame_rect(surface, NULL,
                   gfx_rect(CLIP_LEFT - 1, CLIP_TOP - 1, CLIP_RIGHT + 1, CLIP_BOTTOM + 1), GRAY);
    gfx_fill_rect(surface, &clip, gfx_rect(380, 300, 600, 420), AQUA);
    draw_line(surface, &clip, 380, 354, "a line of text wider than its clip", BLACK, NULL);
}

typedef struct
{
    int32_t x;
    int32_t y;
    GfxColor color;
} Probe;

/*
 * Every probe follows from the geometry above: an edge, an overlap, or a
 * pixel of the glyph 'A' as the Spleen source draws it (rows 1 and 5 are
 * 0x70 and 0xF8).
 */
static const Probe probes[] = {
    {0, 0, MAROON},
    {19, 5, MAROON},
    {20, 5, TEAL},
    {19, 6, TEAL},
    {SWATCH_LEFT + 5 * SWATCH_STEP + 16, SWATCH_TOP + 16, PURPLE},
    {SWATCH_LEFT + 15 * SWATCH_STEP + 31, SWATCH_TOP + 31, WHITE},
    {SWATCH_LEFT + SWATCH_SIZE, SWATCH_TOP + 16, TEAL},
    {WINDOW_LEFT + 1, WINDOW_TOP + 1, WHITE},
    {WINDOW_RIGHT - 1, WINDOW_BOTTOM - 1, BLACK},
    {WINDOW_RIGHT - 2, WINDOW_BOTTOM - 2, GRAY},
    {WINDOW_RIGHT - 4, WINDOW_TOP + 5, NAVY},
    {GLYPH_X + 1, GLYPH_Y + 1, BLACK},
    {GLYPH_X, GLYPH_Y + 1, WHITE},
    {GLYPH_X + 4, GLYPH_Y + 5, BLACK},
    {GLYPH_X + 5, GLYPH_Y + 5, WHITE},
    {TEXT_CLIP_LEFT - 1, TEXT_CLIP_TOP + 5, WHITE},
    {TEXT_CLIP_RIGHT, TEXT_CLIP_TOP + 5, WHITE},
    {TEXT_CLIP_LEFT + 10, TEXT_CLIP_BOTTOM, WHITE},
    {410, 90, RED},
    {470, 150, LIME},
    {440, 180, BLUE},
    {500, 180, BLUE},
    {570, 150, LIME},
    {545, 285, BLUE},
    {639, 479, PURPLE},
    {630, 479, FUCHSIA},
    {0, 470, OLIVE},
    {600, 0, YELLOW},
    {610, 5, TEAL},
    {610, 29, YELLOW},
    {CLIP_LEFT, CLIP_TOP, AQUA},
    {CLIP_RIGHT - 1, CLIP_BOTTOM - 1, AQUA},
    {CLIP_LEFT - 1, CLIP_TOP, GRAY},
    {CLIP_RIGHT, CLIP_BOTTOM - 1, GRAY},
    {390, 310, TEAL},
    {CLIP_RIGHT + 1, 354, TEAL},
};

bool gfx_scene_probe_primitives(const GfxSurface *surface, int *failed_probe)
{
    for (size_t i = 0; i < sizeof(probes) / sizeof(probes[0]); i++) {
        const Probe *probe = &probes[i];
        if (gfx_surface_read(surface, (uint32_t) probe->x, (uint32_t) probe->y) != probe->color) {
            *failed_probe = (int) i;
            return false;
        }
    }

    return true;
}
