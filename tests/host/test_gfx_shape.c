/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "shape.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * Every figure Q14GDI drew on Windows 95 is drawn here and compared with
 * what the probe read back, pixel for pixel. The expected pixels come from
 * the trace itself, w95tests/REF/OSR2/RESULTS/AUTO/Q14GDI.TXT, so nothing is
 * copied out of it by hand. The figures are the probe's own table. Boxes with
 * round corners are held to Q100GSHP's trace in the same way, arcs to
 * Q66GDI's and Q119MDR's, and two ellipses drawn with a mix to Q100GDI's.
 */

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH(probe) STRINGIFY(FOREVER95_W95T_RESULTS) "/" probe ".TXT"

#define CELL 24
#define CLIENT_WIDTH 312
#define CLIENT_HEIGHT 213
#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)
#define MIX_NOT 6U
#define MIX_XORPEN 7U

typedef enum
{
    ShapeLine,
    ShapeRect,
    ShapeEllipse,
    ShapeText
} shape_t;

typedef enum
{
    BRUSH_NONE,
    BRUSH_WHITE,
    BRUSH_LTGRAY,
    BRUSH_GRAY,
    BRUSH_DKGRAY,
    BRUSH_BLACK
} brush_t;

typedef struct
{
    const char *name;
    shape_t shape;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
    /* 0 NULL_PEN, 1 the one-pixel black pen, more a wide one. */
    uint32_t pen;
    brush_t brush;
} Figure;

/* clang-format off */
static const Figure figures[] = {
    {"l_h", ShapeLine, 2, 2, 14, 2, 1, BRUSH_WHITE},
    {"l_hr", ShapeLine, 14, 4, 2, 4, 1, BRUSH_WHITE},
    {"l_v", ShapeLine, 2, 2, 2, 14, 1, BRUSH_WHITE},
    {"l_vr", ShapeLine, 4, 14, 4, 2, 1, BRUSH_WHITE},
    {"l_d", ShapeLine, 2, 2, 12, 12, 1, BRUSH_WHITE},
    {"l_dr", ShapeLine, 12, 12, 2, 2, 1, BRUSH_WHITE},
    {"l_ad", ShapeLine, 12, 2, 2, 12, 1, BRUSH_WHITE},
    {"l_adr", ShapeLine, 2, 12, 12, 2, 1, BRUSH_WHITE},
    {"l_half", ShapeLine, 2, 2, 14, 7, 1, BRUSH_WHITE},
    {"l_halfr", ShapeLine, 14, 7, 2, 2, 1, BRUSH_WHITE},
    {"l_steep", ShapeLine, 2, 2, 7, 14, 1, BRUSH_WHITE},
    {"l_steepr", ShapeLine, 7, 14, 2, 2, 1, BRUSH_WHITE},
    {"l_up", ShapeLine, 2, 14, 15, 9, 1, BRUSH_WHITE},
    {"l_upr", ShapeLine, 15, 9, 2, 14, 1, BRUSH_WHITE},
    {"l_back", ShapeLine, 14, 2, 2, 7, 1, BRUSH_WHITE},
    {"l_backr", ShapeLine, 2, 7, 14, 2, 1, BRUSH_WHITE},
    {"l_odd", ShapeLine, 2, 2, 15, 6, 1, BRUSH_WHITE},
    {"l_oddr", ShapeLine, 15, 6, 2, 2, 1, BRUSH_WHITE},
    {"l_zero", ShapeLine, 5, 5, 5, 5, 1, BRUSH_WHITE},
    {"l_one", ShapeLine, 5, 5, 6, 5, 1, BRUSH_WHITE},
    {"w1_h", ShapeLine, 2, 8, 18, 8, 1, BRUSH_WHITE},
    {"w2_h", ShapeLine, 2, 8, 18, 8, 2, BRUSH_WHITE},
    {"w3_h", ShapeLine, 2, 8, 18, 8, 3, BRUSH_WHITE},
    {"w4_h", ShapeLine, 2, 8, 18, 8, 4, BRUSH_WHITE},
    {"w5_h", ShapeLine, 2, 8, 18, 8, 5, BRUSH_WHITE},
    {"w3_hr", ShapeLine, 18, 8, 2, 8, 3, BRUSH_WHITE},
    {"w3_v", ShapeLine, 8, 2, 8, 18, 3, BRUSH_WHITE},
    {"w3_d", ShapeLine, 4, 4, 16, 16, 3, BRUSH_WHITE},
    {"w3_s", ShapeLine, 6, 8, 7, 8, 3, BRUSH_WHITE},
    {"w3_zero", ShapeLine, 8, 8, 8, 8, 3, BRUSH_WHITE},
    {"w4_zero", ShapeLine, 8, 8, 8, 8, 4, BRUSH_WHITE},
    {"r_a", ShapeRect, 2, 2, 12, 9, 1, BRUSH_WHITE},
    {"r_inv", ShapeRect, 12, 9, 2, 2, 1, BRUSH_WHITE},
    {"r_1", ShapeRect, 2, 2, 3, 3, 1, BRUSH_WHITE},
    {"r_2", ShapeRect, 2, 2, 4, 4, 1, BRUSH_WHITE},
    {"r_3", ShapeRect, 2, 2, 5, 5, 1, BRUSH_WHITE},
    {"r_fill", ShapeRect, 2, 2, 12, 9, 0, BRUSH_BLACK},
    {"r_fill1", ShapeRect, 2, 2, 3, 3, 0, BRUSH_BLACK},
    {"r_fill2", ShapeRect, 2, 2, 4, 4, 0, BRUSH_BLACK},
    {"r_gray", ShapeRect, 2, 2, 12, 9, 1, BRUSH_GRAY},
    {"r_ltgray", ShapeRect, 2, 2, 12, 9, 0, BRUSH_LTGRAY},
    {"r_dkgray", ShapeRect, 2, 2, 12, 9, 0, BRUSH_DKGRAY},
    {"r_solid", ShapeRect, 2, 2, 12, 9, 1, BRUSH_BLACK},
    {"r_nullbr", ShapeRect, 2, 2, 12, 9, 1, BRUSH_NONE},
    {"r_w2", ShapeRect, 4, 4, 16, 12, 2, BRUSH_WHITE},
    {"r_w3", ShapeRect, 4, 4, 16, 12, 3, BRUSH_WHITE},
    {"r_w4", ShapeRect, 4, 4, 16, 12, 4, BRUSH_WHITE},
    {"e_10", ShapeEllipse, 2, 2, 12, 12, 1, BRUSH_WHITE},
    {"e_11", ShapeEllipse, 2, 2, 13, 13, 1, BRUSH_WHITE},
    {"e_11x7", ShapeEllipse, 2, 2, 13, 9, 1, BRUSH_WHITE},
    {"e_18x8", ShapeEllipse, 2, 2, 20, 10, 1, BRUSH_WHITE},
    {"e_8x18", ShapeEllipse, 2, 2, 10, 20, 1, BRUSH_WHITE},
    {"e_20", ShapeEllipse, 1, 1, 21, 21, 1, BRUSH_WHITE},
    {"e_1", ShapeEllipse, 2, 2, 3, 3, 1, BRUSH_WHITE},
    {"e_2", ShapeEllipse, 2, 2, 4, 4, 1, BRUSH_WHITE},
    {"e_3", ShapeEllipse, 2, 2, 5, 5, 1, BRUSH_WHITE},
    {"e_4", ShapeEllipse, 2, 2, 6, 6, 1, BRUSH_WHITE},
    {"e_5", ShapeEllipse, 2, 2, 7, 7, 1, BRUSH_WHITE},
    {"e_6", ShapeEllipse, 2, 2, 8, 8, 1, BRUSH_WHITE},
    {"e_inv", ShapeEllipse, 12, 12, 2, 2, 1, BRUSH_WHITE},
    {"e_fill", ShapeEllipse, 2, 2, 12, 12, 0, BRUSH_BLACK},
    {"e_fill5", ShapeEllipse, 2, 2, 7, 7, 0, BRUSH_BLACK},
    {"e_gray", ShapeEllipse, 2, 2, 14, 12, 1, BRUSH_GRAY},
    {"e_w3", ShapeEllipse, 3, 3, 19, 17, 3, BRUSH_WHITE},
    {"e_w2", ShapeEllipse, 3, 3, 19, 17, 2, BRUSH_WHITE},
    {"t_opaque", ShapeText, 2, 2, 0, 0, 1, BRUSH_NONE},
    {"t_transp", ShapeText, 2, 2, 0, 0, 1, BRUSH_NONE},
};
/* clang-format on */

/*
 * PROVISIONAL (ADR-092): not reproduced. Windows 95's wide diagonal is
 * wider, and text is drawn in another font.
 */
static const char *const provisional[] = {
    "w3_d",
    "t_opaque",
    "t_transp",
};

#define FIGURES (sizeof(figures) / sizeof(figures[0]))
#define PROVISIONAL (sizeof(provisional) / sizeof(provisional[0]))

static uint32_t pixels[CLIENT_WIDTH * CLIENT_HEIGHT];
static GfxColor expected[CLIENT_WIDTH * CLIENT_HEIGHT];
static GfxSurface surface;

static char *trace;

static char *load_trace(const char *path)
{
    FILE *file = fopen(path, "rb");

    if (file == NULL) {
        return NULL;
    }

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    char *text = malloc((size_t) size + 1);
    if (text != NULL && fread(text, 1, (size_t) size, file) == (size_t) size) {
        text[size] = '\0';
    } else {
        free(text);
        text = NULL;
    }
    fclose(file);

    return text;
}

static bool is_provisional(const char *name)
{
    for (size_t index = 0; index < PROVISIONAL; index++) {
        if (strcmp(provisional[index], name) == 0) {
            return true;
        }
    }

    return false;
}

/*
 * The trace's rows for one figure: runs "x+n" of black and "x+n:bbggrr" of
 * anything else, over a white background. Returns whether the figure was
 * found at all.
 */
static bool expected_of(const char *name, int32_t width, int32_t height)
{
    char prefix[64];
    bool found = false;

    for (int32_t index = 0; index < width * height; index++) {
        expected[index] = WHITE;
    }

    snprintf(prefix, sizeof(prefix), "Q14GDI|fig|name=%s|", name);
    found = strstr(trace, prefix) != NULL;

    snprintf(prefix, sizeof(prefix), "Q14GDI|px|fig=%s|y=", name);
    for (const char *line = strstr(trace, prefix); line != NULL; line = strstr(line + 1, prefix)) {
        const char *cursor = line + strlen(prefix);
        int32_t y = (int32_t) strtol(cursor, (char **) &cursor, 10);

        cursor = strstr(cursor, "|r=") + 3;
        while (*cursor != '\0' && *cursor != '\n' && *cursor != '\r') {
            int32_t x = (int32_t) strtol(cursor, (char **) &cursor, 10);
            int32_t run = (int32_t) strtol(cursor + 1, (char **) &cursor, 10);
            GfxColor color = BLACK;

            if (*cursor == ':') {
                uint32_t colorref = (uint32_t) strtoul(cursor + 1, (char **) &cursor, 16);

                color = GFX_RGB(colorref & 0xFF, (colorref >> 8) & 0xFF, (colorref >> 16) & 0xFF);
            }
            for (int32_t index = 0; index < run; index++) {
                expected[y * width + x + index] = color;
            }
            if (*cursor == ',') {
                cursor++;
            }
        }
    }

    return found;
}

/*
 * The rows of a picture in a later probe's trace, black on white: hex digits
 * from the row's first pixel, or a dash for a row like the one above it.
 */
static bool bits_of(const char *text, const char *probe, const char *name, int32_t width,
                    int32_t height)
{
    char prefix[64];
    bool found = false;

    for (int32_t index = 0; index < width * height; index++) {
        expected[index] = WHITE;
    }

    snprintf(prefix, sizeof(prefix), "%s|b|f=%s|", probe, name);
    for (const char *line = strstr(text, prefix); line != NULL; line = strstr(line + 1, prefix)) {
        const char *cursor = line + strlen(prefix);
        int32_t left = 0;

        if (*cursor == 'x') {
            left = (int32_t) strtol(cursor + 2, (char **) &cursor, 10);
            cursor++;
        }

        int32_t y = (int32_t) strtol(cursor + 2, (char **) &cursor, 10);

        found = true;
        for (; *cursor == '|' && y < height; y++) {
            GfxColor *row = &expected[y * width];

            cursor = strchr(cursor, '=') + 1;
            if (*cursor == '-') {
                memcpy(row, row - width, (size_t) width * sizeof(*row));
                cursor++;
            }
            for (int32_t x = left; isxdigit((unsigned char) *cursor); cursor++) {
                char digit[2] = {*cursor, '\0'};
                unsigned long bits = strtoul(digit, NULL, 16);

                for (uint32_t bit = 0; bit < 4; bit++, x++) {
                    if ((bits & (8U >> bit)) != 0 && x < width) {
                        row[x] = BLACK;
                    }
                }
            }
        }
    }

    return found;
}

/*
 * One of the pictures a trace of Q119MAP's has under a name, W a white pixel
 * and K a black one: @p which counts them, one a mapping.
 */
static bool letters_of(const char *text, const char *name, uint32_t which, int32_t width,
                       int32_t height)
{
    char prefix[64];
    int32_t y = 0;

    snprintf(prefix, sizeof(prefix), "Q119MDR|px|f=%s|y=0|", name);

    const char *line = strstr(text, prefix);

    for (; line != NULL && which > 0; which--) {
        line = strstr(line + 1, prefix);
    }

    snprintf(prefix, sizeof(prefix), "Q119MDR|px|f=%s|", name);
    for (; line != NULL && y < height; y++, line = strstr(line + 1, prefix)) {
        const char *cursor = strstr(line, "|r0=");
        int32_t x = 0;

        for (cursor += 4; *cursor != '\r' && *cursor != '\n' && x < width; cursor++) {
            if (*cursor == '|') {
                cursor = strchr(cursor, '=');
                continue;
            }
            expected[y * width + x] = *cursor == 'K' ? BLACK : WHITE;
            x++;
        }
    }

    return y == height;
}

static void clear(int32_t width, int32_t height)
{
    gfx_surface_init(&surface, pixels, (uint32_t) width, (uint32_t) height,
                     (uint32_t) width * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, width, height), WHITE);
}

static GfxColor brush_color(brush_t brush)
{
    switch (brush) {
    case BRUSH_WHITE:
        return WHITE;
    case BRUSH_LTGRAY:
        return GFX_RGB(0xC0, 0xC0, 0xC0);
    case BRUSH_GRAY:
        return GFX_RGB(0x80, 0x80, 0x80);
    case BRUSH_DKGRAY:
        return GFX_RGB(0x40, 0x40, 0x40);
    default:
        return BLACK;
    }
}

static void draw(const Figure *figure)
{
    GfxShapeStyle style = {figure->pen, BLACK, figure->brush != BRUSH_NONE,
                           brush_color(figure->brush), GFX_MIX_COPYPEN};
    GfxRect box = gfx_rect(figure->left, figure->top, figure->right, figure->bottom);

    switch (figure->shape) {
    case ShapeLine:
        gfx_draw_wide_line(&surface, NULL, box.left, box.top, box.right, box.bottom, figure->pen,
                           BLACK, GFX_MIX_COPYPEN);
        break;
    case ShapeRect:
        gfx_draw_rectangle(&surface, NULL, box, &style);
        break;
    case ShapeEllipse:
        gfx_draw_ellipse(&surface, NULL, box, &style);
        break;
    case ShapeText:
        break;
    }
}

/* How many rows differ from Windows 95's. */
static uint32_t rows_differing(int32_t width, int32_t height)
{
    uint32_t rows = 0;

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            if (gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) != expected[y * width + x]) {
                rows++;
                break;
            }
        }
    }

    return rows;
}

static void test_figures(void)
{
    uint32_t checked = 0;

    for (size_t index = 0; index < FIGURES; index++) {
        const Figure *figure = &figures[index];
        char what[96];

        snprintf(what, sizeof(what), "%s is in the trace", figure->name);
        host_expect(what, expected_of(figure->name, CELL, CELL));
        if (is_provisional(figure->name)) {
            continue;
        }

        clear(CELL, CELL);
        draw(figure);
        snprintf(what, sizeof(what), "%s: rows unlike Windows 95's", figure->name);
        host_expect_u32(what, rows_differing(CELL, CELL), 0);
        checked++;
    }

    host_expect_u32("figures held to the trace", checked, FIGURES - PROVISIONAL);
}

/* G01LINE's cross, at its full size. */
static void test_cross(void)
{
    host_expect("the cross is in the trace", expected_of("g01_cross", CLIENT_WIDTH, CLIENT_HEIGHT));
    clear(CLIENT_WIDTH, CLIENT_HEIGHT);
    gfx_draw_line(&surface, NULL, 20, 20, CLIENT_WIDTH - 20, CLIENT_HEIGHT - 20, BLACK,
                  GFX_MIX_COPYPEN);
    gfx_draw_line(&surface, NULL, CLIENT_WIDTH - 20, 20, 20, CLIENT_HEIGHT - 20, BLACK,
                  GFX_MIX_COPYPEN);
    host_expect_u32("G01LINE's cross: rows unlike Windows 95's",
                    rows_differing(CLIENT_WIDTH, CLIENT_HEIGHT), 0);
}

/* G03ELPS's ellipse, 232 by 133 pixels. */
static void test_large_ellipse(void)
{
    GfxShapeStyle style = {1, BLACK, true, WHITE, GFX_MIX_COPYPEN};

    host_expect("the ellipse is in the trace",
                expected_of("g03_ellipse", CLIENT_WIDTH, CLIENT_HEIGHT));
    clear(CLIENT_WIDTH, CLIENT_HEIGHT);
    gfx_draw_ellipse(&surface, NULL, gfx_rect(40, 40, CLIENT_WIDTH - 40, CLIENT_HEIGHT - 40),
                     &style);
    host_expect_u32("G03ELPS's ellipse: rows unlike Windows 95's",
                    rows_differing(CLIENT_WIDTH, CLIENT_HEIGHT), 0);
}

/* A clip is respected: the right half of a cross drawn with only the left allowed. */
static void test_clip(void)
{
    GfxRect left_half = gfx_rect(0, 0, CELL / 2, CELL);
    GfxShapeStyle style = {3, BLACK, true, BLACK, GFX_MIX_COPYPEN};

    clear(CELL, CELL);
    gfx_draw_line(&surface, &left_half, 0, 0, CELL, CELL, BLACK, GFX_MIX_COPYPEN);
    gfx_draw_wide_line(&surface, &left_half, 0, 12, CELL, 12, 3, BLACK, GFX_MIX_COPYPEN);
    gfx_draw_rectangle(&surface, &left_half, gfx_rect(2, 2, 22, 22), &style);
    gfx_draw_ellipse(&surface, &left_half, gfx_rect(0, 0, CELL, CELL), &style);

    bool clean = true;

    for (int32_t y = 0; y < CELL; y++) {
        for (int32_t x = CELL / 2; x < CELL; x++) {
            clean = clean && gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == WHITE;
        }
    }
    host_expect("nothing is drawn outside the clip", clean);
}

/* The surface's rows from @p first up to @p end all @p color, end to end. */
static bool rows_are(int32_t width, int32_t first, int32_t end, GfxColor color)
{
    for (int32_t y = first; y < end; y++) {
        for (int32_t x = 0; x < width; x++) {
            if (gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) != color) {
                return false;
            }
        }
    }

    return true;
}

/*
 * A box far wider than the surface is drawn where it crosses it, as Visual
 * Basic programs draw a gradient: boxes thousands of pixels wide with a pen
 * of two pixels and no brush.
 */
static void test_wide_box(void)
{
    GfxShapeStyle style = {2, BLACK, false, WHITE, GFX_MIX_COPYPEN};
    GfxShapeStyle filled = {1, BLACK, true, GFX_RGB(0xFF, 0x00, 0x00), GFX_MIX_COPYPEN};
    GfxRect widest = gfx_rect(-2000000000, 4, 2000000000, 16);

    clear(CELL, CELL);
    gfx_draw_rectangle(&surface, NULL, gfx_rect(-20, 4, 4871, 16), &style);
    host_expect("a box 4891 wide has its top and bottom edges",
                rows_are(CELL, 3, 5, BLACK) && rows_are(CELL, 14, 16, BLACK));
    host_expect("  and nothing else in sight", rows_are(CELL, 0, 3, WHITE) &&
                                                   rows_are(CELL, 5, 14, WHITE) &&
                                                   rows_are(CELL, 16, CELL, WHITE));

    clear(CELL, CELL);
    gfx_draw_rectangle(&surface, NULL, gfx_rect(-1, -1, GFX_SHAPE_MAX_EXTENT - 1, 9), &style);
    host_expect("a box as wide as one may be too", rows_are(CELL, 7, 9, BLACK));

    clear(CELL, CELL);
    gfx_draw_ellipse(&surface, NULL, widest, &filled);
    gfx_draw_round_rect(&surface, NULL, widest, 9, 9, &filled);
    gfx_draw_arc(&surface, NULL, widest, (GfxPoint) {9, 0}, (GfxPoint) {0, 9}, &filled);
    host_expect("one wider than an int says is no box for a curve", rows_are(CELL, 0, CELL, WHITE));
    gfx_draw_rectangle(&surface, NULL, widest, &filled);
    host_expect("  and has its edges and no fill", rows_are(CELL, 4, 5, BLACK) &&
                                                       rows_are(CELL, 5, 15, WHITE) &&
                                                       rows_are(CELL, 15, 16, BLACK));
}

/*
 * Whether a row ends between where the curve crosses it and where it crosses
 * the next one, give or take a pixel, in arithmetic of its own.
 */
static bool on_the_curve(const GfxCorner *corner, int32_t row)
{
    if (corner->across == 0 || corner->down == 0) {
        return corner->first == 0;
    }

    double across = corner->across;
    double down = corner->down;
    double reach = across - corner->first;
    double here = (down - row) / down;
    double next = row < corner->down ? (down - row - 1.0) / down : 0.0;

    return (reach + 1.0) * (reach + 1.0) >= across * across * (1.0 - here * here) &&
           (reach < 1.0 || (reach - 1.0) * (reach - 1.0) <= across * across * (1.0 - next * next));
}

/* The corner of every ellipse, to the largest a wide pen makes: it widens down to the box's side.
 */
static void test_corners(void)
{
    static const int32_t large[] = {100, 4097, 32767, 65534, GFX_CORNER_MAX_EXTENT};
    const int32_t small = 64;
    const int32_t count = small + (int32_t) (sizeof(large) / sizeof(large[0]));
    uint32_t off_curve = 0;
    uint32_t narrowing = 0;
    uint32_t short_of_side = 0;

    for (int32_t across = 2; across < count; across++) {
        for (int32_t down = 2; down < count; down++) {
            int32_t width = across < small ? across : large[across - small];
            int32_t height = down < small ? down : large[down - small];
            int32_t before = width / 2;
            GfxCorner corner;

            gfx_corner_begin(&corner, width, height, width, height);
            for (int32_t row = 0; 2 * row < height; row++) {
                gfx_corner_next(&corner);
                narrowing += corner.first < 0 || corner.first > before ||
                                     corner.last < corner.first || corner.last > before
                                 ? 1U
                                 : 0U;
                off_curve += row <= corner.down && !on_the_curve(&corner, row) ? 1U : 0U;
                before = corner.first;
            }
            short_of_side += corner.first != 0 ? 1U : 0U;
        }
    }
    host_expect_u32("rows of a corner off its curve", off_curve, 0);
    host_expect_u32("rows of a corner narrower than the one above", narrowing, 0);
    host_expect_u32("corners that end short of the box's side", short_of_side, 0);
}

/*
 * An ellipse mixed into black with R2_XORPEN is the ellipse, where each pixel
 * is written once: of any size, by a brush alone, a thin pen alone or a wide
 * pen with a brush.
 */
static void test_written_once(void)
{
    static const GfxShapeStyle styles[] = {
        {0, WHITE, true, GFX_RGB(0x00, 0xFF, 0x00), MIX_XORPEN, NULL},
        {1, WHITE, false, WHITE, MIX_XORPEN, NULL},
        {4, WHITE, true, GFX_RGB(0x00, 0xFF, 0x00), MIX_XORPEN, NULL},
    };
    uint32_t unlike = 0;

    for (int32_t index = 0; index < 3 * 12 * 12; index++) {
        GfxShapeStyle style = styles[index % 3];
        GfxRect box = gfx_rect(3, 3, 5 + index / 3 % 12, 5 + index / 3 / 12);

        for (uint32_t plain = 0; plain < 2; plain++) {
            style.mix = plain != 0 ? GFX_MIX_COPYPEN : MIX_XORPEN;
            clear(CELL, CELL);
            gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, CELL, CELL), BLACK);
            gfx_draw_ellipse(&surface, NULL, box, &style);
            if (plain == 0) {
                memcpy(expected, pixels, CELL * CELL * sizeof(expected[0]));
            }
        }
        unlike += rows_differing(CELL, CELL) != 0 ? 1U : 0U;
    }
    host_expect_u32("ellipses with a pixel written twice", unlike, 0);
}

static void test_largest_ellipse(void)
{
    GfxShapeStyle style = {0, BLACK, true, BLACK, GFX_MIX_COPYPEN};
    int32_t middle = GFX_SHAPE_MAX_EXTENT / 2;
    GfxRect box =
        gfx_rect(-middle, -middle, GFX_SHAPE_MAX_EXTENT - middle, GFX_SHAPE_MAX_EXTENT - middle);

    clear(CELL, CELL);
    gfx_draw_ellipse(&surface, NULL, box, &style);
    host_expect("the middle of the largest circle fills the surface",
                rows_are(CELL, 0, CELL, BLACK));

    style.pen_width = UINT32_MAX;
    clear(CELL, CELL);
    gfx_draw_ellipse(&surface, NULL, gfx_rect(4, 4, 20, 20), &style);
    host_expect("a pen wider than any box covers it", rows_are(CELL, 0, CELL, BLACK));
}

typedef struct
{
    const char *name;
    GfxRect box;
    int32_t width;
    int32_t height;
} Round;

/* Q100GSHP's round boxes: each with the thin pen alone, then with a brush alone. */
static void test_round_boxes(void)
{
    static const Round rounds[] = {
        {"0", {2, 2, 34, 26}, 0, 0},       {"1", {2, 2, 34, 26}, 1, 1},
        {"2", {2, 2, 34, 26}, 2, 2},       {"3", {2, 2, 34, 26}, 3, 3},
        {"4", {2, 2, 34, 26}, 4, 4},       {"5", {2, 2, 34, 26}, 5, 5},
        {"8", {2, 2, 34, 26}, 8, 8},       {"12x6", {2, 2, 34, 26}, 12, 6},
        {"6x12", {2, 2, 34, 26}, 6, 12},   {"31x23", {2, 2, 34, 26}, 31, 23},
        {"32x24", {2, 2, 34, 26}, 32, 24}, {"40", {2, 2, 34, 26}, 40, 40},
        {"neg8", {2, 2, 34, 26}, -8, -8},  {"32x0", {2, 2, 34, 26}, 32, 0},
        {"odd", {3, 3, 20, 14}, 7, 5},     {"thin", {2, 2, 30, 5}, 8, 8},
        {"tall", {2, 2, 7, 26}, 8, 8},     {"q52", {1, 1, 15, 15}, 6, 6},
    };
    GfxShapeStyle outline = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    GfxShapeStyle fill = {0, WHITE, true, BLACK, GFX_MIX_COPYPEN, NULL};
    GfxShapeStyle wide = {3, BLACK, true, WHITE, GFX_MIX_COPYPEN, NULL};
    char *text = load_trace(TRACE_PATH("Q100GSHP"));

    host_expect("Q100GSHP's trace is readable", text != NULL);
    if (text == NULL) {
        return;
    }

    for (size_t index = 0; index < sizeof(rounds) / sizeof(rounds[0]); index++) {
        const Round *round = &rounds[index];

        for (uint32_t filled = 0; filled < 2; filled++) {
            char name[32];
            char what[96];

            snprintf(name, sizeof(name), "%s%s", filled != 0 ? "i_" : "o_", round->name);
            snprintf(what, sizeof(what), "%s is in the trace", name);
            host_expect(what, bits_of(text, "Q100GSHP", name, 40, 32));
            clear(40, 32);
            gfx_draw_round_rect(&surface, NULL, round->box, round->width, round->height,
                                filled != 0 ? &fill : &outline);
            snprintf(what, sizeof(what), "%s: rows unlike Windows 95's", name);
            host_expect_u32(what, rows_differing(40, 32), 0);
        }
    }

    host_expect("w3_8 is in the trace", bits_of(text, "Q100GSHP", "w3_8", 40, 32));
    clear(40, 32);
    gfx_draw_round_rect(&surface, NULL, gfx_rect(2, 2, 34, 26), 8, 8, &wide);
    host_expect_u32("w3_8: rows unlike Windows 95's", rows_differing(40, 32), 0);
    free(text);
}

/*
 * Through a clip a figure has the pixels it has without one, those too that
 * a wide pen puts there from rows out of sight, and there are none outside.
 */
static void test_rows_in_sight(void)
{
    static const uint32_t pens[] = {0, 1, 7};
    GfxRect box = gfx_rect(10, 10, 210, 190);
    GfxPoint right = {210, 100};
    GfxPoint left = {10, 100};
    uint32_t differing = 0;

    for (size_t pen = 0; pen < sizeof(pens) / sizeof(pens[0]); pen++) {
        GfxShapeStyle style = {pens[pen], BLACK, true, GFX_RGB(0x80, 0x80, 0x80), GFX_MIX_COPYPEN};

        for (int32_t top = 0; top < CLIENT_HEIGHT; top += 5) {
            GfxRect strip = gfx_rect(0, top, CLIENT_WIDTH, top + 5);

            for (uint32_t arc = 0; arc < 2; arc++) {
                clear(CLIENT_WIDTH, CLIENT_HEIGHT);
                if (arc == 0) {
                    gfx_draw_ellipse(&surface, NULL, box, &style);
                } else {
                    gfx_draw_arc(&surface, NULL, box, right, left, &style);
                    gfx_draw_pie(&surface, NULL, box, left, right, &style);
                }
                for (int32_t index = 0; index < CLIENT_WIDTH * CLIENT_HEIGHT; index++) {
                    int32_t y = index / CLIENT_WIDTH;

                    expected[index] = y >= strip.top && y < strip.bottom ? pixels[index] : WHITE;
                }
                clear(CLIENT_WIDTH, CLIENT_HEIGHT);
                if (arc == 0) {
                    gfx_draw_ellipse(&surface, &strip, box, &style);
                } else {
                    gfx_draw_arc(&surface, &strip, box, right, left, &style);
                    gfx_draw_pie(&surface, &strip, box, left, right, &style);
                }
                differing += rows_differing(CLIENT_WIDTH, CLIENT_HEIGHT);
            }
        }
    }
    host_expect_u32("rows of a figure that a clip changes", differing, 0);
}

/* What a flood from the surface's edges reaches without crossing black: what no outline closes in.
 */
static void flood_from_outside(uint8_t *reached, int32_t width, int32_t height)
{
    bool grew = true;

    memset(reached, 0, (size_t) (width * height));
    while (grew) {
        grew = false;
        for (int32_t index = 0; index < width * height; index++) {
            int32_t x = index % width;
            int32_t y = index / width;

            if (reached[index] != 0 ||
                gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == BLACK) {
                continue;
            }
            if (x == 0 || y == 0 || x == width - 1 || y == height - 1 || reached[index - 1] != 0 ||
                reached[index + 1] != 0 || reached[index - width] != 0 ||
                reached[index + width] != 0) {
                reached[index] = 1;
                grew = true;
            }
        }
    }
}

/*
 * Slices of many boxes between twelve directions: the brush never gets past
 * the outline, and every pixel that is well inside of the slice, or well
 * outside of it, is what the plane's geometry has it be.
 */
static void test_pies(void)
{
    enum
    {
        SIDE = 44,
        WAYS = 12
    };
    /* A twelfth of a turn apart, none along an axis, in thousandths. */
    static const int32_t ways[WAYS][2] = {{994, 110},   {806, 592},  {402, 916},   {-110, 994},
                                          {-592, 806},  {-916, 402}, {-994, -110}, {-806, -592},
                                          {-402, -916}, {110, -994}, {592, -806},  {916, -402}};
    static uint8_t reached[SIDE * SIDE];
    const GfxShapeStyle style = {1, BLACK, true, GFX_RGB(0xC0, 0xC0, 0xC0), 13, NULL, false};
    uint32_t leaks = 0;
    uint32_t wrong = 0;
    uint32_t judged = 0;

    for (uint32_t trial = 0; trial < 7U * 6U * WAYS * WAYS; trial++) {
        int32_t width = 9 + 5 * (int32_t) (trial / (6U * WAYS * WAYS));
        int32_t height = 8 + 6 * (int32_t) (trial / (WAYS * WAYS) % 6U);
        uint32_t from = trial / WAYS % WAYS;
        uint32_t turn = trial % WAYS + 1U;
        const int32_t *first = ways[from];
        const int32_t *last = ways[(from + turn) % WAYS];
        GfxRect box = gfx_rect(2, 3, 2 + width, 3 + height);
        double middle_x = (box.left + box.right - 1) / 2.0;
        double middle_y = (box.top + box.bottom - 1) / 2.0;
        double margin = 4.0 / (width < height ? width : height);

        clear(SIDE, SIDE);
        gfx_draw_pie(
            &surface, NULL, box,
            (GfxPoint) {(int32_t) middle_x + 5 * first[0], (int32_t) middle_y - 5 * first[1]},
            (GfxPoint) {(int32_t) middle_x + 5 * last[0], (int32_t) middle_y - 5 * last[1]},
            &style);
        flood_from_outside(reached, SIDE, SIDE);
        for (int32_t index = 0; index < SIDE * SIDE; index++) {
            double dx = index % SIDE - middle_x;
            double dy = middle_y - index / SIDE;
            double across = 2 * dx / width;
            double down = 2 * dy / height;
            double square = across * across + down * down;
            /* How far to the slice's side of each radial's line, in pixels. */
            double past_first = (dy * first[0] - dx * first[1]) / 1000;
            double before_last = (dx * last[1] - dy * last[0]) / 1000;
            bool near_line = turn != WAYS && ((past_first > -1.6 && past_first < 1.6) ||
                                              (before_last > -1.6 && before_last < 1.6));
            bool inside = turn == WAYS || (turn <= WAYS / 2 ? past_first > 0 && before_last > 0
                                                            : past_first > 0 || before_last > 0);
            GfxColor color =
                gfx_surface_read(&surface, (uint32_t) (index % SIDE), (uint32_t) (index / SIDE));

            leaks += reached[index] != 0 && color == style.brush ? 1U : 0U;
            if (color == BLACK || near_line ||
                (square > (1 - margin) * (1 - margin) && square < (1 + margin) * (1 + margin))) {
                continue;
            }
            judged++;
            wrong += (color == style.brush) != (inside && square < 1) ? 1U : 0U;
        }
    }
    host_expect_u32("no brush outside of a slice's outline", leaks, 0);
    host_expect_u32("a slice where the plane has it", wrong, 0);
    host_expect("with enough to judge by", judged > 1000000U);
}

/*
 * SetROP2's sixteen mixes, each written out as the SDK defines it rather
 * than from the bit numbering gfx_mix_rect uses.
 */
static uint32_t mixed(uint32_t mix, uint32_t pen, uint32_t destination)
{
    switch (mix) {
    case 1:
        return 0;
    case 2:
        return ~(pen | destination);
    case 3:
        return ~pen & destination;
    case 4:
        return ~pen;
    case 5:
        return pen & ~destination;
    case 6:
        return ~destination;
    case 7:
        return pen ^ destination;
    case 8:
        return ~(pen & destination);
    case 9:
        return pen & destination;
    case 10:
        return ~(pen ^ destination);
    case 11:
        return destination;
    case 12:
        return ~pen | destination;
    case 13:
        return pen;
    case 14:
        return pen | ~destination;
    case 15:
        return pen | destination;
    default:
        return 0xFFFFFFFFU;
    }
}

static void test_mixes(void)
{
    GfxColor pen = GFX_RGB(0x0F, 0xF0, 0x33);
    GfxColor destination = GFX_RGB(0x55, 0x3C, 0xC3);
    bool every = true;

    for (uint32_t mix = 1; mix <= 16; mix++) {
        clear(2, 1);
        gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 2, 1), destination);
        gfx_mix_rect(&surface, NULL, gfx_rect(0, 0, 1, 1), pen, mix);

        uint32_t want = mixed(mix, pen, destination) & 0x00FFFFFFU;

        every = every && gfx_surface_read(&surface, 0, 0) == want &&
                gfx_surface_read(&surface, 1, 0) == destination;
    }
    host_expect("the sixteen mixes as the SDK defines them, beside the rectangle untouched", every);
}

/* With R2_XORPEN every pixel a shape covers is mixed once, so drawing it twice undoes it. */
static void test_xor_twice(void)
{
    GfxShapeStyle style = {1, GFX_RGB(0xFF, 0x00, 0xFF), true, GFX_RGB(0x00, 0xFF, 0x00), 7};
    bool undone = true;

    clear(CELL, CELL);
    for (uint32_t round = 0; round < 2; round++) {
        gfx_draw_rectangle(&surface, NULL, gfx_rect(2, 3, 20, 17), &style);
        gfx_draw_ellipse(&surface, NULL, gfx_rect(4, 1, 23, 22), &style);
        gfx_draw_line(&surface, NULL, 1, 22, 22, 2, style.pen, style.mix);
        gfx_draw_wide_line(&surface, NULL, 3, 12, 21, 12, 3, style.pen, style.mix);
    }
    for (int32_t y = 0; y < CELL; y++) {
        for (int32_t x = 0; x < CELL; x++) {
            undone = undone && gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) == WHITE;
        }
    }
    host_expect("shapes mixed twice with R2_XORPEN leave nothing", undone);

    clear(CELL, CELL);
    gfx_draw_rectangle(&surface, NULL, gfx_rect(2, 3, 20, 17), &style);
    host_expect("one R2_XORPEN rectangle shows", gfx_surface_read(&surface, 2, 3) != WHITE &&
                                                     gfx_surface_read(&surface, 19, 16) != WHITE &&
                                                     gfx_surface_read(&surface, 2, 9) != WHITE);
}

/*
 * Q53GAME linedda (run 4; the probe's trace is not in REF): the points
 * Windows 95's LineDDA handed out for each line, a hex digit of x then one of
 * y per point, in the order given.
 */
typedef struct
{
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    const char *points;
} DdaLine;

static void test_dda(void)
{
    static const DdaLine lines[] = {
        {2, 6, 12, 6, "2636465666768696A6B6"},   {12, 6, 2, 6, "C6B6A696867666564636"},
        {6, 2, 6, 12, "62636465666768696A6B"},   {6, 12, 6, 2, "6C6B6A69686766656463"},
        {2, 2, 10, 10, "2233445566778899"},      {10, 10, 2, 2, "AA99887766554433"},
        {2, 4, 13, 8, "2434455565768697A7B7C8"}, {13, 8, 2, 4, "D8C8B7A797867665554534"},
        {4, 2, 8, 13, "42435455566768797A7B8C"}, {8, 13, 4, 2, "8D8C7B7A79686756555443"},
        {2, 11, 12, 5, "2B3A4A5969788797A6B6"},  {7, 7, 7, 7, ""},
    };

    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        const DdaLine *line = &lines[i];
        uint32_t length = gfx_line_length(line->x0, line->y0, line->x1, line->y1);
        char got[64];

        host_expect_u32("points", length, (uint32_t) strlen(line->points) / 2);
        for (uint32_t index = 0; index < length; index++) {
            int32_t x;
            int32_t y;

            gfx_line_point(line->x0, line->y0, line->x1, line->y1, index, &x, &y);
            got[index * 2] = "0123456789ABCDEF"[x & 15];
            got[index * 2 + 1] = "0123456789ABCDEF"[y & 15];
        }
        got[length * 2] = '\0';
        host_expect_string("LineDDA's points", got, line->points);
    }
}

typedef struct
{
    const char *name;
    int32_t x0;
    int32_t y0;
    int32_t x1;
    int32_t y1;
    /* Each row's x from the row below the line's top, 'X' for none (rows 0 to 26). */
    const char *columns;
} SteepLine;

/*
 * Lines steeper than they are wide, drawn both ways, as Q66GDI read them on
 * Windows 95: a half-way column goes towards the column the line starts
 * from at its top, so the line whose x falls keeps its top column for three
 * rows, as the one whose x rises does (Q66GDI ln_sdn, ln_sup, ln_pdn,
 * ln_pup).
 */
static void test_steep_lines(void)
{
    static const SteepLine lines[] = {
        {"ln_sdn", 10, 2, 4, 26, "XXAAA999988887777666655554X"},
        {"ln_sup", 4, 26, 10, 2, "XXXAA9999888877776666555544"},
        {"ln_pdn", 4, 2, 10, 26, "XX44455556666777788889999AX"},
        {"ln_pup", 10, 26, 4, 2, "XXX4455556666777788889999AA"},
    };

    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        const SteepLine *line = &lines[i];
        bool right = true;

        clear(32, 28);
        gfx_draw_line(&surface, NULL, line->x0, line->y0, line->x1, line->y1, BLACK,
                      GFX_MIX_COPYPEN);
        for (int32_t y = 0; y < 27; y++) {
            char want = line->columns[y];

            for (int32_t x = 0; x < 32; x++) {
                bool lit = pixels[y * 32 + x] == BLACK;
                bool wanted = want != 'X' && x == (want >= 'A' ? want - 'A' + 10 : want - '0');

                right = right && lit == wanted;
            }
        }
        host_expect(line->name, right);
    }
}

typedef struct
{
    const char *name;
    GfxPoint curve[4];
    const char *points;
} FlatCurve;

/*
 * Curves flattened as Windows 95 flattens them: the ends of the pieces that
 * draw four of run 12's twelve curves (Q100GDI b_small, b_arch, b_s, b_cusp,
 * whose pixels these ends, joined as LineTo joins points, reproduce).
 */
static void test_beziers(void)
{
    static const FlatCurve curves[] = {
        {"b_small", {{4, 12}, {8, 2}, {16, 2}, {20, 12}}, "8,6 12,5 16,6 20,12"},
        {"b_arch",
         {{4, 40}, {16, 4}, {48, 4}, {60, 40}},
         "9,28 16,20 24,15 32,13 40,15 48,20 55,28 60,40"},
        {"b_s",
         {{4, 60}, {60, 60}, {4, 4}, {60, 4}},
         "13,59 20,58 25,55 29,51 31,47 32,42 32,32 32,22 33,17 36,13 39,9 44,6 51,5 60,4"},
        {"b_cusp",
         {{4, 50}, {60, 4}, {4, 4}, {60, 50}},
         "13,42 20,35 25,29 29,24 31,20 32,18 32,16 32,16 32,16 32,18 33,20 36,24 39,29 44,35 "
         "51,42 60,50"},
    };

    for (size_t i = 0; i < sizeof(curves) / sizeof(curves[0]); i++) {
        GfxPoint points[32];
        char got[256];
        size_t at = 0;
        uint32_t count = gfx_bezier_points(curves[i].curve, points, 32);

        got[0] = '\0';
        for (uint32_t index = 0; index < count && at < sizeof(got) - 16; index++) {
            at += (size_t) snprintf(got + at, sizeof(got) - at, index == 0 ? "%d,%d" : " %d,%d",
                                    (int) points[index].x, (int) points[index].y);
        }
        host_expect_string(curves[i].name, got, curves[i].points);
    }
}

/* A patterned brush fills with its cells, lined up on its origin; the pen keeps its colour. */
static void test_pattern(void)
{
    static const uint8_t checks[GFX_PATTERN_SIZE] = {0xAA, 0x55, 0xAA, 0x55,
                                                     0xAA, 0x55, 0xAA, 0x55};
    GfxBrush brush;
    GfxShapeStyle style = {1, BLACK, true, WHITE, GFX_MIX_COPYPEN, &brush};
    uint32_t wrong = 0;

    gfx_brush_bits(&brush, checks, BLACK, WHITE);
    brush.origin_x = 1;
    brush.origin_y = 0;
    clear(40, 40);
    gfx_draw_rectangle(&surface, NULL, gfx_rect(10, 10, 20, 20), &style);
    for (int32_t y = 11; y < 19; y++) {
        for (int32_t x = 11; x < 19; x++) {
            GfxColor want = ((x - 1 + y) % 2 == 0) ? BLACK : WHITE;

            wrong += gfx_surface_read(&surface, (uint32_t) x, (uint32_t) y) != want ? 1U : 0U;
        }
    }
    host_expect_u32("the inside is the pattern, from the brush's origin", wrong, 0);
    host_expect("the outline is the pen's", gfx_surface_read(&surface, 10, 15) == BLACK &&
                                                gfx_surface_read(&surface, 15, 19) == BLACK);

    clear(40, 40);
    gfx_draw_ellipse(&surface, NULL, gfx_rect(10, 10, 30, 30), &style);
    host_expect("an ellipse's inside is the pattern too",
                gfx_surface_read(&surface, 20, 20) != gfx_surface_read(&surface, 21, 20) &&
                    gfx_surface_read(&surface, 20, 20) == gfx_surface_read(&surface, 21, 21));
}

/*
 * Q52BMP2's polygon, a triangle with a black pen: its outline is the black
 * pixels of the trace, its inside the hatched ones, and nothing else is
 * touched.
 */
static void test_polygon(void)
{
    static const GfxPoint triangle[3] = {{1, 14}, {8, 1}, {14, 14}};
    GfxShapeStyle style = {1, BLACK, true, WHITE, GFX_MIX_COPYPEN, NULL};
    FILE *file = fopen(STRINGIFY(FOREVER95_W95T_RESULTS) "/Q52BMP2.TXT", "rb");
    char line[160];
    uint32_t rows = 0;
    uint32_t wrong = 0;
    GfxColor untouched = GFX_RGB(0x12, 0x34, 0x56);

    host_expect("Q52BMP2's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }

    clear(16, 16);
    gfx_fill_rect(&surface, NULL, gfx_rect(0, 0, 16, 16), untouched);
    gfx_draw_polygon(&surface, NULL, triangle, 3, &style);
    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned y;
        char pixels[20];

        if (sscanf(line, "Q52BMP2|px|f=poly_h|y=%u|x=0|r0=%16s", &y, pixels) != 2 || y >= 16) {
            continue;
        }
        for (uint32_t x = 0; x < 16; x++) {
            GfxColor got = gfx_surface_read(&surface, x, y);
            GfxColor want = pixels[x] == 'K' ? BLACK : pixels[x] == 'T' ? untouched : WHITE;

            wrong += got != want ? 1U : 0U;
        }
        rows++;
    }
    fclose(file);

    host_expect_u32("all 16 of the polygon's rows were read", rows, 16);
    host_expect_u32("its 256 pixels, outline, inside and outside, as Windows 95's", wrong, 0);
    host_expect("one point draws nothing", (gfx_draw_polygon(&surface, NULL, triangle, 1, &style),
                                            gfx_surface_read(&surface, 8, 8) == WHITE));
}

/* The pixels one polygon's runs hold, one byte each, over a canvas of 64 by 64. */
static uint8_t run_pixels[64][64];

static void put_run(void *context, int32_t y, int32_t left, int32_t right)
{
    (void) context;
    for (int32_t x = left; x <= right; x++) {
        run_pixels[y][x] = 1;
    }
}

/*
 * One of Q100GSHP's polygons without its outline, against the rows of its
 * picture: "x=3|y=4|0=000C000|1=-|...", each row's pixels as hexadecimal
 * digits from column x, four to a digit, "-" for a row like the one before.
 * A row the trace does not name is empty.
 */
static void expect_runs(const char *name, const GfxPoint *points, uint32_t count, bool winding,
                        uint32_t area)
{
    static uint8_t wanted[64][64];
    FILE *file = fopen(STRINGIFY(FOREVER95_W95T_RESULTS) "/Q100GSHP.TXT", "rb");
    char head[64];
    char line[256];
    uint32_t read = 0;
    uint32_t wrong = 0;

    host_expect("Q100GSHP's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }
    memset(wanted, 0, sizeof(wanted));
    memset(run_pixels, 0, sizeof(run_pixels));
    snprintf(head, sizeof(head), "Q100GSHP|b|f=%s|", name);
    while (fgets(line, sizeof(line), file) != NULL) {
        unsigned x0;
        unsigned y0;
        char *at = line + strlen(head);

        if (strncmp(line, head, strlen(head)) != 0 || sscanf(at, "x=%u|y=%u", &x0, &y0) != 2) {
            continue;
        }
        at = strchr(strchr(at, '|') + 1, '|');
        for (uint32_t row = y0; at != NULL && row < 64U; row++) {
            char *digit = strchr(at, '=') + 1;

            at = strchr(digit, '|');
            if (*digit == '-') {
                memcpy(wanted[row], wanted[row - 1U], sizeof(wanted[row]));
                continue;
            }
            for (uint32_t x = x0; isxdigit((unsigned char) *digit); digit++) {
                char one[2] = {*digit, '\0'};
                unsigned long bits = strtoul(one, NULL, 16);

                for (uint32_t bit = 0; bit < 4U; bit++, x++) {
                    wanted[row][x] = (bits >> (3U - bit)) & 1U;
                }
            }
        }
    }
    fclose(file);

    gfx_polygon_runs(points, count, winding, put_run, NULL);
    for (uint32_t y = 0; y < 64U; y++) {
        for (uint32_t x = 0; x < 64U; x++) {
            read += wanted[y][x];
            wrong += wanted[y][x] != run_pixels[y][x] ? 1U : 0U;
        }
    }
    host_expect_u32("the trace's rows hold the polygon's area", read, area);
    host_expect_u32("a polygon's rows run as Windows 95's", wrong, 0);
}

/*
 * Q119PTH's triangle, whose upper edge goes six columns a row, against the
 * rectangles of its region: "rects|i=0|r=4,5,12,6|r=...", those of the first
 * region the trace has.
 */
static void expect_triangle(void)
{
    static const GfxPoint triangle[3] = {{4, 4}, {34, 9}, {12, 33}};
    FILE *file = fopen(STRINGIFY(FOREVER95_W95T_RESULTS) "/Q119PTH.TXT", "rb");
    char line[256];
    uint32_t read = 0;
    uint32_t wrong = 0;
    bool inside = false;

    host_expect("Q119PTH's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }
    memset(run_pixels, 0, sizeof(run_pixels));
    gfx_polygon_runs(triangle, 3, false, put_run, NULL);
    while (fgets(line, sizeof(line), file) != NULL) {
        bool rects = strncmp(line, "Q119PTH|rects|", 14) == 0;

        if (inside && !rects) {
            break;
        }
        inside = strncmp(line, "Q119PTH|rgn|f=open|k=3|box=4,4,34,33|", 37) == 0 || inside;
        for (char *at = rects ? strstr(line, "|r=") : NULL; at != NULL; at = strstr(at, "|r=")) {
            int left;
            int top;
            int right;
            int bottom;

            if (sscanf(at, "|r=%d,%d,%d,%d", &left, &top, &right, &bottom) != 4) {
                break;
            }
            at += 3;
            for (int32_t y = top; y < bottom && y < 64; y++) {
                for (int32_t x = left; x < right && x < 64; x++) {
                    read++;
                    wrong += run_pixels[y][x] == 0 ? 1U : 0U;
                    run_pixels[y][x] = 0;
                }
            }
        }
    }
    fclose(file);
    for (uint32_t y = 0; y < 64U; y++) {
        for (uint32_t x = 0; x < 64U; x++) {
            wrong += run_pixels[y][x];
        }
    }
    host_expect("the triangle's rows were read", read > 300);
    host_expect_u32("the triangle's rows run as Windows 95's", wrong, 0);
}

/*
 * Run 12's polygons, whose edges are steep, shallow, crossing and both: a
 * crossing is rounded to the nearest column, and a shallow edge's is where a
 * line drawn along it leaves the row.
 */
static void test_polygon_runs(void)
{
    static const GfxPoint star[5] = {{16, 2}, {8, 27}, {29, 12}, {3, 12}, {24, 27}};
    static const GfxPoint steep[3] = {{10, 2}, {4, 26}, {20, 26}};
    static const GfxPoint bow[4] = {{2, 2}, {20, 12}, {20, 2}, {2, 12}};

    expect_runs("rastar", star, 5, false, 150);
    expect_runs("rwstar", star, 5, true, 216);
    expect_runs("rasteep", steep, 3, false, 182);
    expect_runs("rwsteep", steep, 3, true, 182);
    expect_runs("rabow", bow, 4, false, 90);
    expect_runs("rwbow", bow, 4, true, 90);
    expect_triangle();
}

/*
 * Q100GDI's ellipse with R2_XORPEN and with R2_NOT: a red brush, and a black
 * outline over it, which takes some of the brush's pixels a second time. The
 * trace has the pixels that are not white in the end.
 */
static void test_mixed_ellipse(void)
{
    static const struct
    {
        const char *name;
        uint32_t mix;
    } figures_mixed[] = {{"xell", MIX_XORPEN}, {"nell", MIX_NOT}};
    char *text = load_trace(TRACE_PATH("Q100GDI"));

    host_expect("Q100GDI's trace is readable", text != NULL);
    if (text == NULL) {
        return;
    }

    for (size_t index = 0; index < 2; index++) {
        const char *name = figures_mixed[index].name;
        GfxShapeStyle style = {
            1, BLACK, true, GFX_RGB(0xFF, 0x00, 0x00), figures_mixed[index].mix, NULL};
        char what[96];

        snprintf(what, sizeof(what), "%s is in the trace", name);
        host_expect(what, bits_of(text, "Q100GDI", name, CELL, CELL));
        clear(CELL, CELL);
        gfx_draw_ellipse(&surface, NULL, gfx_rect(2, 2, 22, 14), &style);
        for (int32_t at = 0; at < CELL * CELL; at++) {
            GfxRect pixel = gfx_rect(at % CELL, at / CELL, at % CELL + 1, at / CELL + 1);

            if (gfx_surface_read(&surface, (uint32_t) pixel.left, (uint32_t) pixel.top) != WHITE) {
                gfx_fill_rect(&surface, NULL, pixel, BLACK);
            }
        }
        snprintf(what, sizeof(what), "%s: rows unlike Windows 95's", name);
        host_expect_u32(what, rows_differing(CELL, CELL), 0);
    }
    free(text);
}

typedef struct
{
    const char *name;
    GfxRect box;
    GfxPoint start;
    GfxPoint end;
} ArcFigure;

static void test_measured_arcs(void)
{
    static const ArcFigure arcs[] = {
        {"arc_q1", {4, 4, 28, 24}, {28, 14}, {16, 4}},
        {"arc_q2", {4, 4, 28, 24}, {16, 4}, {4, 14}},
        {"arc_q3", {4, 4, 28, 24}, {4, 14}, {16, 24}},
        {"arc_q4", {4, 4, 28, 24}, {16, 24}, {28, 14}},
        {"arc_full", {4, 4, 28, 24}, {28, 14}, {28, 14}},
        {"arc_fullx", {4, 4, 28, 24}, {40, 40}, {40, 40}},
        {"arc_270", {4, 4, 28, 24}, {28, 14}, {16, 24}},
        {"arc_270b", {4, 4, 28, 24}, {16, 4}, {28, 14}},
        {"arc_far", {4, 4, 28, 24}, {100, -60}, {-80, 30}},
        {"arc_diag", {4, 4, 28, 24}, {28, 4}, {4, 24}},
        {"arc_odd", {5, 5, 26, 22}, {26, 13}, {15, 5}},
        {"arc_small", {4, 4, 8, 8}, {8, 6}, {6, 4}},
    };
    GfxShapeStyle style = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    char *text = load_trace(TRACE_PATH("Q66GDI"));

    host_expect("Q66GDI's trace is readable", text != NULL);
    if (text == NULL) {
        return;
    }

    for (size_t index = 0; index < sizeof(arcs) / sizeof(arcs[0]); index++) {
        const ArcFigure *arc = &arcs[index];
        char what[96];

        snprintf(what, sizeof(what), "%s is in the trace", arc->name);
        host_expect(what, bits_of(text, "Q66GDI", arc->name, 32, 28));
        clear(32, 28);
        gfx_draw_arc(&surface, NULL, arc->box, arc->start, arc->end, &style);
        snprintf(what, sizeof(what), "%s: rows unlike Windows 95's", arc->name);
        host_expect_u32(what, rows_differing(32, 28), 0);
    }
    free(text);
}

/* Q119MDR's arc in the four mappings that scale or turn it, in the board's own pixels. */
static void test_mapped_arcs(void)
{
    static const ArcFigure arcs[] = {
        {"up", {4, 3, 43, 27}, {43, 10}, {7, 3}},
        {"down", {4, 28, 43, 4}, {43, 21}, {7, 28}},
        {"small", {5, 27, 44, 3}, {44, 19}, {8, 27}},
        {"left", {43, 3, 4, 27}, {4, 10}, {40, 3}},
    };
    GfxShapeStyle style = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    char *text = load_trace(TRACE_PATH("Q119MDR"));

    host_expect("Q119MDR's trace is readable", text != NULL);
    if (text == NULL) {
        return;
    }

    for (uint32_t index = 0; index < sizeof(arcs) / sizeof(arcs[0]); index++) {
        const ArcFigure *arc = &arcs[index];
        char what[96];

        snprintf(what, sizeof(what), "the arc mapped %s is in the trace", arc->name);
        host_expect(what, letters_of(text, "arc", index + 1, 48, 32));
        clear(48, 32);
        gfx_draw_arc(&surface, NULL, arc->box, arc->start, arc->end, &style);
        snprintf(what, sizeof(what), "the arc mapped %s: rows unlike Windows 95's", arc->name);
        host_expect_u32(what, rows_differing(48, 32), 0);
    }
    free(text);
}

/*
 * An arc between two pixels of the outline, as Visual Basic draws every one
 * of its own, starts at the first and ends before the second, in boxes of
 * every size: with the one drawn the other way it is the whole outline, and
 * no pixel is in both.
 */
static void test_arc_ends(void)
{
    const int32_t most = 26;
    GfxShapeStyle style = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    GfxShapeStyle other = {1, WHITE, false, WHITE, MIX_XORPEN, NULL};
    uint32_t radials = 0;
    uint32_t missed = 0;
    uint32_t unlike = 0;

    for (int32_t width = 2; width <= most; width++) {
        for (int32_t height = 2; height <= most; height++) {
            GfxRect box = gfx_rect(0, 0, width, height);

            clear(width, height);
            gfx_draw_ellipse(&surface, NULL, box, &style);
            memcpy(expected, pixels, (size_t) (width * height) * sizeof(expected[0]));

            for (int32_t at = 0; at < width * height; at++) {
                GfxPoint start = {at % width, at / width};
                GfxPoint end = {width - 1 - start.x, height - 1 - start.y};

                if (expected[at] != BLACK) {
                    continue;
                }

                clear(width, height);
                gfx_draw_arc(&surface, NULL, box, start, end, &style);
                radials++;
                missed += pixels[at] != BLACK ? 1U : 0U;
                /* A pixel in both would be white again. */
                gfx_draw_arc(&surface, NULL, box, end, start, &other);
                unlike += rows_differing(width, height) != 0 ? 1U : 0U;
            }
        }
    }
    host_expect("arcs were drawn from every pixel of every outline", radials > 20000U);
    host_expect_u32("arcs that don't start at the pixel their radial goes through", missed, 0);
    host_expect_u32("arcs that don't make up the outline with their other part", unlike, 0);
}

/* An arc from the right of an ellipse to its left is its upper half, the end's pixel left out. */
static void test_arc(void)
{
    GfxShapeStyle style = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    GfxShapeStyle whole = {1, BLACK, false, WHITE, GFX_MIX_COPYPEN, NULL};
    GfxPoint right = {40, 20};
    GfxPoint left = {0, 20};
    uint32_t upper = 0;
    uint32_t lower = 0;
    uint32_t outline = 0;

    clear(40, 40);
    gfx_draw_ellipse(&surface, NULL, gfx_rect(0, 0, 40, 40), &whole);
    for (uint32_t y = 0; y < 40; y++) {
        for (uint32_t x = 0; x < 40; x++) {
            outline += gfx_surface_read(&surface, x, y) == BLACK ? 1U : 0U;
        }
    }

    clear(40, 40);
    gfx_draw_arc(&surface, NULL, gfx_rect(0, 0, 40, 40), right, left, &style);
    for (uint32_t y = 0; y < 40; y++) {
        for (uint32_t x = 0; x < 40; x++) {
            if (gfx_surface_read(&surface, x, y) == BLACK) {
                upper += y < 20 ? 1U : 0U;
                lower += y >= 20 ? 1U : 0U;
            }
        }
    }
    host_expect("the arc is the upper half, and the pixel below it that it starts from",
                upper != 0 && lower == 1);
    host_expect_u32("and half of the outline", upper, outline / 2);

    clear(40, 40);
    gfx_draw_arc(&surface, NULL, gfx_rect(0, 0, 40, 40), right, right, &style);
    upper = 0;
    for (uint32_t y = 0; y < 40; y++) {
        for (uint32_t x = 0; x < 40; x++) {
            upper += gfx_surface_read(&surface, x, y) == BLACK ? 1U : 0U;
        }
    }
    host_expect_u32("radials that coincide draw the whole outline", upper, outline);

    /* Radials through far points: a quarter, whose products need more than 32 bits. */
    GfxPoint far_right = {30000, -30000};
    GfxPoint far_left = {-30000, -30000};

    clear(40, 40);
    gfx_draw_arc(&surface, NULL, gfx_rect(0, 0, 40, 40), far_right, far_left, &style);
    upper = 0;
    lower = 0;
    for (uint32_t y = 0; y < 40; y++) {
        for (uint32_t x = 0; x < 40; x++) {
            if (gfx_surface_read(&surface, x, y) == BLACK) {
                upper += y < 10 ? 1U : 0U;
                lower += y >= 10 ? 1U : 0U;
            }
        }
    }
    host_expect("radials through far points draw the quarter between them",
                lower == 0 && upper + 2U >= outline / 4U && upper <= outline / 4U + 2U);
}

void test_gfx_shape(void)
{
    trace = load_trace(TRACE_PATH("Q14GDI"));
    host_expect("the Q14GDI trace can be read", trace != NULL);
    if (trace == NULL) {
        return;
    }

    test_dda();
    test_steep_lines();
    test_beziers();
    test_figures();
    test_cross();
    test_large_ellipse();
    test_corners();
    test_round_boxes();
    test_clip();
    test_wide_box();
    test_largest_ellipse();
    test_rows_in_sight();
    test_pies();
    test_mixes();
    test_xor_twice();
    test_written_once();
    test_mixed_ellipse();
    test_pattern();
    test_polygon();
    test_polygon_runs();
    test_arc();
    test_measured_arcs();
    test_mapped_arcs();
    test_arc_ends();
    free(trace);
    trace = NULL;
}
