/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "text.h"

#include <stdio.h>
#include <string.h>

#define WIDTH 40
#define HEIGHT 16
#define STRIDE (WIDTH + 1)

#define SENTINEL 0xA5A5A5A5U
#define INK GFX_RGB(0, 0, 0)
#define PAPER GFX_RGB(0xC0, 0xC0, 0xC0)

static uint32_t storage[STRIDE * HEIGHT];
static GfxSurface surface;

/* Spleen 6x12 2.2.0, straight from the BDF source. */
static const uint8_t capital_a[12] = {0x00, 0x70, 0x88, 0x88, 0x88, 0xF8,
                                      0x88, 0x88, 0x88, 0x00, 0x00, 0x00};
static const uint8_t e_acute[12] = {0x10, 0x20, 0x00, 0x78, 0x88, 0x88,
                                    0xF8, 0x80, 0x78, 0x00, 0x00, 0x00};
static const uint8_t question[12] = {0x00, 0x70, 0x88, 0x08, 0x10, 0x20,
                                     0x20, 0x00, 0x20, 0x00, 0x00, 0x00};

static void reset(void)
{
    for (uint32_t i = 0; i < STRIDE * HEIGHT; i++) {
        storage[i] = SENTINEL;
    }

    gfx_surface_init(&surface, storage, WIDTH, HEIGHT, STRIDE * GFX_BYTES_PER_PIXEL,
                     gfx_format_xrgb8888());
}

/*
 * What every word of the buffer should hold, worked out from the glyph rows
 * the test itself carries rather than from text.c.
 */
static void expect_text(const char *what, GfxRect limit, int32_t x, int32_t y,
                        const uint8_t *const *glyphs, uint32_t length, bool opaque)
{
    int wrong = 0;
    int first_x = -1;
    int first_y = -1;

    for (int32_t py = 0; py < HEIGHT; py++) {
        for (int32_t px = 0; px < STRIDE; px++) {
            uint32_t expected = SENTINEL;
            bool visible = px < WIDTH && px >= limit.left && px < limit.right && py >= limit.top &&
                           py < limit.bottom;
            int64_t offset = (int64_t) px - x;

            if (visible && offset >= 0 && offset < (int64_t) length * 6 && py >= y && py < y + 12) {
                const uint8_t *glyph = glyphs[offset / 6];
                bool set = (glyph[py - y] & (0x80U >> (offset % 6))) != 0;
                if (set) {
                    expected = INK;
                } else if (opaque) {
                    expected = PAPER;
                }
            }

            if (storage[py * STRIDE + px] != expected) {
                if (wrong == 0) {
                    first_x = px;
                    first_y = py;
                }
                wrong++;
            }
        }
    }

    if (wrong != 0) {
        printf("  %s: %d words wrong, first at (%d, %d)\n", what, wrong, first_x, first_y);
    }

    host_expect(what, wrong == 0);
}

static void test_metrics(void)
{
    const GfxFont *font = gfx_font_system();
    GfxFace face = gfx_face_plain(font);

    static char spaces[100];

    host_expect_u32("width", font->maximum_width, 6);
    host_expect_u32("average width", font->average_width, 6);
    host_expect_u32("height", font->height, 12);
    host_expect_u32("ascent", font->ascent, 9);

    bool fixed = true;
    for (uint32_t byte = 0; byte < 256; byte++) {
        fixed = fixed && gfx_font_width(font, (uint8_t) byte) == 6;
    }
    host_expect("every byte is 6 wide", fixed);

    GfxRect extent = gfx_text_extent(&face, 2, 3, "abcd", 4, NULL);
    host_expect("extent",
                extent.left == 2 && extent.top == 3 && extent.right == 26 && extent.bottom == 15);

    memset(spaces, ' ', sizeof(spaces));
    GfxRect far = gfx_text_extent(&face, INT32_MAX - 10, 0, spaces, sizeof(spaces), NULL);
    host_expect("extent stops at the edge of the plane", far.right == INT32_MAX);
}

static void test_code_page_map(void)
{
    const GfxFont *font = gfx_font_system();

    host_expect("A from the BDF", memcmp(gfx_font_rows(font, 'A'), capital_a, 12) == 0);
    host_expect("0xE9 is e acute", memcmp(gfx_font_rows(font, 0xE9), e_acute, 12) == 0);
    host_expect("? from the BDF", memcmp(gfx_font_rows(font, '?'), question, 12) == 0);
    host_expect("undefined 0x81 falls back", gfx_font_rows(font, 0x81) == gfx_font_rows(font, '?'));
    host_expect("the euro sign is missing and falls back",
                gfx_font_rows(font, 0x80) == gfx_font_rows(font, '?'));
    host_expect("NUL falls back", gfx_font_rows(font, 0x00) == gfx_font_rows(font, '?'));
    host_expect("DEL falls back", gfx_font_rows(font, 0x7F) == gfx_font_rows(font, '?'));
    host_expect("space is its own", gfx_font_rows(font, ' ') != gfx_font_rows(font, '?'));
}

static void test_opaque_and_transparent(void)
{
    const GfxFont *font = gfx_font_system();
    GfxFace face = gfx_face_plain(font);
    const uint8_t *two[] = {capital_a, e_acute};
    GfxColor paper = PAPER;
    GfxRect all = gfx_rect(0, 0, WIDTH, HEIGHT);

    reset();
    gfx_draw_text(&surface, NULL, 1, 2, &face, "A\xE9", 2, NULL, INK, &paper);
    expect_text("opaque", all, 1, 2, two, 2, true);

    reset();
    gfx_draw_text(&surface, NULL, 1, 2, &face, "A\xE9", 2, NULL, INK, NULL);
    expect_text("transparent", all, 1, 2, two, 2, false);

    const uint8_t *fallback[] = {question};
    reset();
    gfx_draw_text(&surface, NULL, 0, 0, &face, "\0", 1, NULL, INK, &paper);
    expect_text("a NUL byte draws the fallback", all, 0, 0, fallback, 1, true);
}

static void test_clipping(void)
{
    const GfxFont *font = gfx_font_system();
    GfxFace face = gfx_face_plain(font);
    const uint8_t *three[] = {capital_a, capital_a, capital_a};
    GfxColor paper = PAPER;

    GfxRect middle = gfx_rect(3, 4, 5, 9);
    reset();
    gfx_draw_text(&surface, &middle, 0, 1, &face, "AAA", 3, NULL, INK, &paper);
    expect_text("clipped inside a glyph", middle, 0, 1, three, 3, true);

    GfxRect across = gfx_rect(4, 0, 9, HEIGHT);
    reset();
    gfx_draw_text(&surface, &across, 0, 1, &face, "AAA", 3, NULL, INK, &paper);
    expect_text("clipped across two cells", across, 0, 1, three, 3, true);

    GfxRect all = gfx_rect(0, 0, WIDTH, HEIGHT);
    reset();
    gfx_draw_text(&surface, NULL, -8, -5, &face, "AAA", 3, NULL, INK, &paper);
    expect_text("off the top left", all, -8, -5, three, 3, true);

    reset();
    gfx_draw_text(&surface, NULL, 30, 10, &face, "AAA", 3, NULL, INK, &paper);
    expect_text("off the bottom right", all, 30, 10, three, 3, true);

    /* Only the last few cells of a long line land on the surface. */
    static const uint8_t *many[40];
    char line[40];
    for (int i = 0; i < 40; i++) {
        many[i] = capital_a;
        line[i] = 'A';
    }
    reset();
    gfx_draw_text(&surface, NULL, -200, 0, &face, line, 40, NULL, INK, &paper);
    expect_text("a long line mostly left of the surface", all, -200, 0, many, 40, true);

    reset();
    gfx_draw_text(&surface, NULL, WIDTH, 0, &face, "AAA", 3, NULL, INK, &paper);
    gfx_draw_text(&surface, NULL, 0, HEIGHT, &face, "AAA", 3, NULL, INK, &paper);
    gfx_draw_text(&surface, NULL, 0, 0, &face, "AAA", 0, NULL, INK, &paper);
    gfx_draw_text(&surface, NULL, INT32_MAX - 3, 0, &face, "AAA", 3, NULL, INK, &paper);
    expect_text("nothing visible", all, 0, 0, many, 0, true);
}

/*
 * A drawing call says beforehand which pixels it can touch, by the extent:
 * whatever the face's style and the advances a program gave, those going back
 * included, nothing may be drawn outside it.
 */
static void test_extent_holds_all(void)
{
    static const int32_t advances[][4] = {
        {6, 6, 6, 6}, {2, 2, 2, 2}, {9, -5, 3, 0}, {-4, -4, -4, 9}};
    GfxColor paper = PAPER;
    uint32_t outside = 0;

    for (uint32_t style = 0; style < 8; style++) {
        GfxFace face = gfx_face_plain(gfx_font_system());

        face.bold = (style & 1U) != 0;
        face.italic = (style & 2U) != 0;
        face.scale = (style & 4U) != 0 ? 2 : 1;
        for (size_t spacing = 0; spacing < sizeof(advances) / sizeof(advances[0]); spacing++) {
            const int32_t *dx = spacing == 0 ? NULL : advances[spacing];
            GfxRect extent = gfx_text_extent(&face, 14, 2, "WA_/", 4, dx);

            reset();
            gfx_draw_text(&surface, NULL, 14, 2, &face, "WA_/", 4, dx, INK,
                          spacing % 2 == 0 ? &paper : NULL);
            for (int32_t y = 0; y < HEIGHT; y++) {
                for (int32_t x = 0; x < WIDTH; x++) {
                    bool within = x >= extent.left && x < extent.right && y >= extent.top &&
                                  y < extent.bottom;

                    outside += storage[y * STRIDE + x] != SENTINEL && !within ? 1U : 0U;
                }
            }
        }
    }
    host_expect_u32("pixels drawn outside the extent", outside, 0);
}

void test_gfx_text(void)
{
    test_extent_holds_all();
    test_metrics();
    test_code_page_map();
    test_opaque_and_transparent();
    test_clipping();
}
