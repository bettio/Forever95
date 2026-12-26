/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "bitmap.h"
#include "gui_obm.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/*
 * The blits, stretches, brushes and DIB conversions Q34BMP measured on
 * Windows 95, done again here and compared with the trace itself,
 * w95tests/REF/OSR2/RESULTS/AUTO/Q34BMP.TXT: its pixel strips, its raster
 * operations' read-backs and its GetDIBits checksums. The pictures are the
 * probe's own, rebuilt from its source.
 */

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q34BMP.TXT"

#define MAX_LINES 1024
#define MAX_LINE 512
#define MAX_SIDE 16
#define UNKNOWN 0xFF000000U

#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)

static const GfxColor vga[16] = {
    GFX_RGB(0, 0, 0),       GFX_RGB(128, 0, 0),   GFX_RGB(0, 128, 0),   GFX_RGB(128, 128, 0),
    GFX_RGB(0, 0, 128),     GFX_RGB(128, 0, 128), GFX_RGB(0, 128, 128), GFX_RGB(192, 192, 192),
    GFX_RGB(128, 128, 128), GFX_RGB(255, 0, 0),   GFX_RGB(0, 255, 0),   GFX_RGB(255, 255, 0),
    GFX_RGB(0, 0, 255),     GFX_RGB(255, 0, 255), GFX_RGB(0, 255, 255), GFX_RGB(255, 255, 255),
};

static char trace[MAX_LINES][MAX_LINE];
static uint32_t trace_count;

static void load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    trace_count = 0;
    if (file == NULL) {
        return;
    }
    while (trace_count < MAX_LINES && fgets(trace[trace_count], MAX_LINE, file) != NULL) {
        trace[trace_count][strcspn(trace[trace_count], "\r\n")] = '\0';
        trace_count++;
    }
    fclose(file);
}

/* The value of "|key=" in a line, copied out, or false. */
static bool field(const char *line, const char *key, char *out, size_t size)
{
    char pattern[32];
    const char *at;
    size_t length;

    snprintf(pattern, sizeof(pattern), "|%s=", key);
    at = strstr(line, pattern);
    if (at == NULL) {
        return false;
    }
    at += strlen(pattern);
    length = strcspn(at, "|");
    if (length >= size) {
        length = size - 1;
    }
    memcpy(out, at, length);
    out[length] = '\0';

    return true;
}

static bool is_kind(const char *line, const char *kind)
{
    char pattern[32];

    snprintf(pattern, sizeof(pattern), "Q34BMP|%s|", kind);

    return strncmp(line, pattern, strlen(pattern)) == 0;
}

/* The line of a kind whose f= is name. */
static const char *find_line(const char *kind, const char *name)
{
    char value[64];

    for (uint32_t index = 0; index < trace_count; index++) {
        if (is_kind(trace[index], kind) && field(trace[index], "f", value, sizeof(value)) &&
            strcmp(value, name) == 0) {
            return trace[index];
        }
    }

    return NULL;
}

static uint32_t hex_field(const char *line, const char *key)
{
    char value[32];

    if (line == NULL || !field(line, key, value, sizeof(value))) {
        return 0xDEADBEEFU;
    }

    return (uint32_t) strtoul(value, NULL, 16);
}

/* The letters PROBEPX gives the sixteen VGA colours. */
static GfxColor fixed_letter(char letter)
{
    static const struct
    {
        char letter;
        GfxColor color;
    } letters[] = {
        {'K', GFX_RGB(0, 0, 0)},       {'N', GFX_RGB(0, 0, 128)},     {'G', GFX_RGB(128, 128, 128)},
        {'S', GFX_RGB(192, 192, 192)}, {'W', GFX_RGB(255, 255, 255)}, {'T', GFX_RGB(0, 128, 128)},
        {'m', GFX_RGB(128, 0, 0)},     {'e', GFX_RGB(0, 128, 0)},     {'o', GFX_RGB(128, 128, 0)},
        {'p', GFX_RGB(128, 0, 128)},   {'r', GFX_RGB(255, 0, 0)},     {'l', GFX_RGB(0, 255, 0)},
        {'y', GFX_RGB(255, 255, 0)},   {'b', GFX_RGB(0, 0, 255)},     {'f', GFX_RGB(255, 0, 255)},
        {'c', GFX_RGB(0, 255, 255)},
    };

    for (size_t index = 0; index < sizeof(letters) / sizeof(letters[0]); index++) {
        if (letters[index].letter == letter) {
            return letters[index].color;
        }
    }

    return UNKNOWN;
}

/* A letter defined on one of the strip's "pxk" lines. */
static GfxColor legend_letter(const char *name, char letter)
{
    char key[2] = {letter, '\0'};
    char value[16];

    for (uint32_t index = 0; index < trace_count; index++) {
        char strip[64];

        if (is_kind(trace[index], "pxk") && field(trace[index], "f", strip, sizeof(strip)) &&
            strcmp(strip, name) == 0 && field(trace[index], key, value, sizeof(value))) {
            return (GfxColor) strtoul(value, NULL, 16);
        }
    }

    return UNKNOWN;
}

/* A strip's pixels as Windows 95 read them back; UNKNOWN where the trace cannot say. */
static bool expected_strip(const char *name, GfxColor out[MAX_SIDE][MAX_SIDE], uint32_t *width,
                           uint32_t *height)
{
    bool any = false;

    *width = 0;
    *height = 0;
    for (uint32_t index = 0; index < trace_count; index++) {
        char strip[64];
        char text[64];
        char row[MAX_SIDE + 1];

        if (!is_kind(trace[index], "px") || !field(trace[index], "f", strip, sizeof(strip)) ||
            strcmp(strip, name) != 0 || !field(trace[index], "y", text, sizeof(text)) ||
            !field(trace[index], "r0", row, sizeof(row))) {
            continue;
        }

        uint32_t y = (uint32_t) strtoul(text, NULL, 10);

        for (uint32_t x = 0; row[x] != '\0' && x < MAX_SIDE && y < MAX_SIDE; x++) {
            GfxColor color = fixed_letter(row[x]);

            if (color == UNKNOWN && row[x] != '?') {
                color = legend_letter(name, row[x]);
            }
            out[y][x] = color;
            if (x + 1 > *width) {
                *width = x + 1;
            }
        }
        if (y + 1 > *height) {
            *height = y + 1;
        }
        any = true;
    }

    return any;
}

static uint32_t pixels[MAX_SIDE * MAX_SIDE];
static uint32_t source_pixels[MAX_SIDE * MAX_SIDE];

static void make_surface(GfxSurface *surface, uint32_t *storage, uint32_t width, uint32_t height)
{
    gfx_surface_init(surface, storage, width, height, width * 4U, gfx_format_xrgb8888());
}

static void fill(GfxSurface *surface, GfxColor color)
{
    for (uint32_t y = 0; y < surface->height; y++) {
        for (uint32_t x = 0; x < surface->width; x++) {
            gfx_surface_row(surface, y)[x] = color;
        }
    }
}

static void set_pixel(GfxSurface *surface, uint32_t x, uint32_t y, GfxColor color)
{
    gfx_surface_row(surface, y)[x] = color;
}

static void expect_strip(const char *name, const GfxSurface *surface)
{
    GfxColor expected[MAX_SIDE][MAX_SIDE];
    uint32_t width;
    uint32_t height;
    char what[96];
    bool same = true;
    uint32_t known = 0;

    if (!expected_strip(name, expected, &width, &height)) {
        snprintf(what, sizeof(what), "Q34BMP has a strip %s", name);
        host_expect(what, false);
        return;
    }
    for (uint32_t y = 0; y < height && y < surface->height; y++) {
        for (uint32_t x = 0; x < width && x < surface->width; x++) {
            GfxColor want = expected[y][x];
            GfxColor got = gfx_surface_read(surface, x, y);

            if (want == UNKNOWN) {
                continue;
            }
            known++;
            if (want != got) {
                if (same) {
                    printf("    %s (%u,%u): got %06X, Windows 95 %06X\n", name, x, y, got, want);
                }
                same = false;
            }
        }
    }
    snprintf(what, sizeof(what), "strip %s: %u pixels as Windows 95's", name, known);
    host_expect(what, same && known != 0);
}

/* ---- raster operations ------------------------------------------------------ */

static void test_rops(void)
{
    for (uint32_t index = 0; index < trace_count; index++) {
        const char *line = trace[index];
        char name[32];
        char what[96];

        if (!is_kind(line, "rop") || !field(line, "f", name, sizeof(name))) {
            continue;
        }

        uint32_t code = hex_field(line, "r");
        uint8_t rop = (uint8_t) (code >> 16);
        GfxSurface destination;
        GfxSurface source_surface;
        GfxSource source = {&source_surface, false, BLACK, WHITE, WHITE};
        GfxBrush brush;
        uint8_t rows[GFX_PATTERN_SIZE];
        uint32_t read = 0;

        /* Pixel i holds pattern bit 2, source bit 1 and destination bit 0 of i. */
        make_surface(&destination, pixels, 8, 1);
        make_surface(&source_surface, source_pixels, 8, 1);
        for (uint32_t x = 0; x < 8; x++) {
            set_pixel(&destination, x, 0, (x & 1U) != 0 ? WHITE : BLACK);
            set_pixel(&source_surface, x, 0, (x & 2U) != 0 ? WHITE : BLACK);
        }
        memset(rows, 0x0F, sizeof(rows));
        gfx_brush_bits(&brush, rows, WHITE, BLACK);

        GfxBlt blt = {
            &destination, false, gfx_rect(0, 0, 8, 1), gfx_rect(0, 0, 8, 1), &source, 0, 0,
            &brush,       rop};

        gfx_blt(&blt);
        for (uint32_t x = 0; x < 8; x++) {
            if (gfx_surface_read(&destination, x, 0) == WHITE) {
                read |= 1U << x;
            }
        }
        snprintf(what, sizeof(what), "rop %s: truth table", name);
        host_expect_u32(what, read, hex_field(line, "idx"));

        /* Three colours, one pixel. */
        set_pixel(&destination, 0, 0, GFX_RGB(0x55, 0xAA, 0x0F));
        set_pixel(&source_surface, 0, 0, GFX_RGB(0x33, 0xCC, 0xF0));
        gfx_brush_solid(&brush, GFX_RGB(0x0F, 0x55, 0xAA));
        blt.rect = gfx_rect(0, 0, 1, 1);
        gfx_blt(&blt);

        GfxColor mixed = gfx_surface_read(&destination, 0, 0);
        uint32_t colorref =
            (GFX_COLOR_BLUE(mixed) << 16) | (GFX_COLOR_GREEN(mixed) << 8) | GFX_COLOR_RED(mixed);

        snprintf(what, sizeof(what), "rop %s: colours", name);
        host_expect_u32(what, colorref, hex_field(line, "c"));
    }
    host_expect("rop: uses source", gfx_rop3_uses_source(0xCC) && !gfx_rop3_uses_source(0xF0) &&
                                        !gfx_rop3_uses_source(0x55));
    host_expect("rop: uses pattern", gfx_rop3_uses_pattern(0xF0) && !gfx_rop3_uses_pattern(0xCC));
    host_expect("rop: uses destination",
                gfx_rop3_uses_destination(0x55) && !gfx_rop3_uses_destination(0xCC));
}

/* ---- monochrome ------------------------------------------------------------- */

static void test_mono(void)
{
    GfxSurface destination;
    GfxSurface source_surface;
    GfxBrush brush;
    uint8_t rows[GFX_PATTERN_SIZE];

    /* m2c: mono 0x0F onto colour, the destination's red text and blue background. */
    make_surface(&source_surface, source_pixels, 8, 1);
    for (uint32_t x = 0; x < 8; x++) {
        set_pixel(&source_surface, x, 0, x >= 4 ? WHITE : BLACK);
    }
    make_surface(&destination, pixels, 8, 1);
    fill(&destination, BLACK);

    GfxSource mono = {&source_surface, true, GFX_RGB(255, 0, 0), GFX_RGB(0, 0, 255), WHITE};
    GfxBlt blt = {&destination, false, gfx_rect(0, 0, 8, 1), gfx_rect(0, 0, 8, 1), &mono, 0, 0,
                  NULL,         0xCC};

    gfx_blt(&blt);
    expect_strip("m2c", &destination);

    /* c2m: only the source's background colour itself is white. */
    static const GfxColor row[8] = {
        GFX_RGB(10, 20, 30),    GFX_RGB(200, 100, 50), GFX_RGB(10, 20, 31), GFX_RGB(10, 20, 30),
        GFX_RGB(255, 255, 255), GFX_RGB(0, 0, 0),      GFX_RGB(11, 20, 30), GFX_RGB(10, 20, 30),
    };

    for (uint32_t x = 0; x < 8; x++) {
        set_pixel(&source_surface, x, 0, row[x]);
    }
    fill(&destination, BLACK);

    GfxSource colour = {&source_surface, false, BLACK, WHITE, GFX_RGB(10, 20, 30)};

    blt.destination_mono = true;
    blt.source = &colour;
    gfx_blt(&blt);
    expect_strip("c2m", &destination);

    /* mpat: a mono pattern brush, 0 the text colour and 1 the background. */
    static const uint16_t stripes[8] = {0x0F0F, 0xF0F0, 0x0F0F, 0xF0F0,
                                        0x3333, 0xCCCC, 0xFFFF, 0x0000};

    for (uint32_t y = 0; y < 8; y++) {
        rows[y] = (uint8_t) (stripes[y] & 0xFFU);
    }
    gfx_brush_bits(&brush, rows, GFX_RGB(0, 0, 255), GFX_RGB(255, 0, 0));
    make_surface(&destination, pixels, 8, 8);
    fill(&destination, BLACK);
    blt.destination_mono = false;
    blt.source = NULL;
    blt.brush = &brush;
    blt.rect = gfx_rect(0, 0, 8, 8);
    blt.clip = blt.rect;
    blt.rop = 0xF0;
    gfx_blt(&blt);
    expect_strip("mpat", &destination);

    /* A hatch brush lays the DC's background colour even when it is transparent. */
    host_expect("hatch: HS_DIAGCROSS exists", gfx_hatch_rows(5, rows));
    gfx_brush_bits(&brush, rows, GFX_RGB(255, 0, 0), GFX_RGB(0, 0, 255));
    fill(&destination, WHITE);
    gfx_blt(&blt);
    expect_strip("hatch_o", &destination);
    expect_strip("hatch_t", &destination);
    host_expect("hatch: no seventh style", !gfx_hatch_rows(6, rows));

    host_expect("mono: grey 128 and green are white",
                gfx_mono_is_white(GFX_RGB(128, 128, 128)) && gfx_mono_is_white(GFX_RGB(0, 255, 0)));
    host_expect("mono: red, blue and teal are black", !gfx_mono_is_white(GFX_RGB(255, 0, 0)) &&
                                                          !gfx_mono_is_white(GFX_RGB(0, 0, 255)) &&
                                                          !gfx_mono_is_white(GFX_RGB(0, 128, 128)));
    host_expect("mono: GetNearestColor's greys", !gfx_mono_is_white(GFX_RGB(100, 100, 100)) &&
                                                     gfx_mono_is_white(GFX_RGB(160, 160, 160)));
    host_expect("mono: grey 127 is white, grey 126 black (Q52BMP2 mono grey)",
                gfx_mono_is_white(GFX_RGB(127, 127, 127)) &&
                    !gfx_mono_is_white(GFX_RGB(126, 126, 126)));
    host_expect("mono: yellow 168 is black, 172 white (Q52BMP2 mono yellow)",
                !gfx_mono_is_white(GFX_RGB(168, 168, 0)) &&
                    gfx_mono_is_white(GFX_RGB(172, 172, 0)));

    /* Every hatch as Q52BMP2 hatch read it back: HS_HORIZONTAL and HS_CROSS on row 4. */
    static const uint8_t hatches[6][8] = {
        {0x00, 0x00, 0x00, 0x00, 0xFF, 0x00, 0x00, 0x00},
        {0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08, 0x08},
        {0x80, 0x40, 0x20, 0x10, 0x08, 0x04, 0x02, 0x01},
        {0x01, 0x02, 0x04, 0x08, 0x10, 0x20, 0x40, 0x80},
        {0x08, 0x08, 0x08, 0x08, 0xFF, 0x08, 0x08, 0x08},
        {0x81, 0x42, 0x24, 0x18, 0x18, 0x24, 0x42, 0x81},
    };

    for (uint32_t style = 0; style < 6; style++) {
        host_expect("hatch: each style's rows are Windows 95's",
                    gfx_hatch_rows(style, rows) && memcmp(rows, hatches[style], 8) == 0);
    }
}

/* ---- stretching ------------------------------------------------------------- */

typedef struct Stretch
{
    const char *name;
    int source_kind;
    int32_t width;
    int32_t height;
    int32_t x;
    int32_t y;
    int32_t dest_width;
    int32_t dest_height;
    uint32_t mode;
} Stretch;

enum
{
    SOURCE_SIXTEEN,
    SOURCE_MONO_CHECKER,
    SOURCE_COLOUR_CHECKER
};

static void make_source(GfxSurface *surface, int kind)
{
    if (kind == SOURCE_SIXTEEN) {
        make_surface(surface, source_pixels, 4, 4);
        for (uint32_t y = 0; y < 4; y++) {
            for (uint32_t x = 0; x < 4; x++) {
                set_pixel(surface, x, y, vga[(y * 4 + x + 1) % 16]);
            }
        }
        return;
    }
    make_surface(surface, source_pixels, 8, 8);
    for (uint32_t y = 0; y < 8; y++) {
        for (uint32_t x = 0; x < 8; x++) {
            if (kind == SOURCE_MONO_CHECKER) {
                /* 0x5555 on even rows, 0xAAAA on odd ones, most significant bit first. */
                bool set = ((x + y) & 1U) != 0;

                set_pixel(surface, x, y, set ? WHITE : BLACK);
            } else {
                set_pixel(surface, x, y,
                          ((x + y) & 1U) != 0 ? GFX_RGB(255, 0, 0) : GFX_RGB(0, 0, 255));
            }
        }
    }
}

static void test_stretch(void)
{
    static const Stretch stretches[] = {
        {"grow", SOURCE_SIXTEEN, 4, 4, 0, 0, 8, 8, GFX_STRETCH_DELETESCANS},
        {"mirror", SOURCE_SIXTEEN, 4, 4, 3, 0, -4, 4, GFX_STRETCH_DELETESCANS},
        {"flip", SOURCE_SIXTEEN, 4, 4, 0, 3, 4, -4, GFX_STRETCH_DELETESCANS},
        {"shr_cc", SOURCE_SIXTEEN, 4, 4, 0, 0, 2, 2, GFX_STRETCH_DELETESCANS},
        {"shr_bow", SOURCE_SIXTEEN, 4, 4, 0, 0, 2, 2, GFX_STRETCH_ANDSCANS},
        {"shr_wob", SOURCE_SIXTEEN, 4, 4, 0, 0, 2, 2, GFX_STRETCH_ORSCANS},
        {"shr_ht", SOURCE_SIXTEEN, 4, 4, 0, 0, 2, 2, GFX_STRETCH_HALFTONE},
        {"mck_bow", SOURCE_MONO_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_ANDSCANS},
        {"mck_wob", SOURCE_MONO_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_ORSCANS},
        {"mck_cc", SOURCE_MONO_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_DELETESCANS},
        {"cck_bow", SOURCE_COLOUR_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_ANDSCANS},
        {"cck_wob", SOURCE_COLOUR_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_ORSCANS},
        {"cck_ht", SOURCE_COLOUR_CHECKER, 8, 8, 0, 0, 4, 4, GFX_STRETCH_HALFTONE},
    };

    for (size_t index = 0; index < sizeof(stretches) / sizeof(stretches[0]); index++) {
        const Stretch *one = &stretches[index];
        GfxSurface destination;
        GfxSurface source_surface;

        make_source(&source_surface, one->source_kind);
        make_surface(&destination, pixels, 8, 8);
        fill(&destination, WHITE);

        /* The mono checker paints with the memory DC's black text on white. */
        GfxSource source = {&source_surface, one->source_kind == SOURCE_MONO_CHECKER, BLACK, WHITE,
                            WHITE};
        GfxStretch stretch = {&destination,
                              false,
                              one->x,
                              one->y,
                              one->dest_width,
                              one->dest_height,
                              gfx_rect(0, 0, 8, 8),
                              &source,
                              0,
                              0,
                              one->width,
                              one->height,
                              NULL,
                              0xCC,
                              one->mode};

        gfx_stretch(&stretch);
        expect_strip(one->name, &destination);
    }
}

/* A stretch along one axis: where from and where to, and the source pixel each one shows. */
typedef struct
{
    const char *name;
    bool rows;
    int32_t size;
    int32_t from;
    int32_t from_extent;
    int32_t to;
    int32_t to_extent;
    /* In base 36, '.' for a pixel left as it was. */
    const char *shows;
} AxisStretch;

/*
 * Windows 95's pictures along one axis: Q119MDR's bitblt, from and dib and
 * Q100GCLP's flipst; and Visual Basic's PaintPicture, whose picture's sum
 * only these columns and rows give.
 */
static void test_stretch_axes(void)
{
    static const AxisStretch axes[] = {
        {"8 columns to 12", false, 12, 0, 8, 0, 12, "001223445667"},
        {"8 rows to 12", true, 8, 0, 8, 0, 12, "011233455677"},
        {"5 rows to 7", true, 8, 0, 5, 0, 7, "0112334"},
        {"4 columns to 18", false, 4, 0, 4, 0, 18, "000001111222223333"},
        {"16 columns to 36", false, 16, 0, 16, 0, 36, "00111223344555667788999AABBCCDDDEEFF"},
        {"16 rows to 30", true, 16, 0, 16, 0, 30, "0011223445566778899AABCCDDEEFF"},
        {"12 columns to 18, turned", false, 12, 0, 12, 17, -18, "BBA998776554332110"},
        {"4 columns to 18, turned", false, 4, 0, 4, 17, -18, "333332222111110000"},
        {"5 rows to 7, turned", true, 8, 0, 5, 6, -7, "4332110"},
        {"8 rows to 12, turned", true, 8, 0, 8, 11, -12, "776554332110"},
        {"16 columns to 15, turned", false, 16, 0, 16, 14, -15, "FEDCBA876543210"},
        {"16 columns turned to 15", false, 16, 15, -16, 0, 15, "FEDCBA876543210"},
        {"3 columns of 12 to 2", false, 12, 4, 3, 0, 2, "45"},
        {"2 rows of 8 to 3", true, 8, 4, 2, 0, 3, "455"},
        {"8 rows past the bottom", true, 8, 2, 8, 0, 8, "234567.."},
        {"8 rows turned, past the top", true, 8, 6, -8, 0, 8, "65432100"},
        {"8 rows turned to 16, from past the bottom", true, 8, 8, -8, 0, 16, "7777665544332211"},
        {"12 columns turned to 24, from past the right", false, 12, 12, -12, 0, 24,
         "BBBBAA998877665544332211"},
        {"4 columns turned, from two past the right", false, 4, 5, -4, 0, 4, ".332"},
        {"18 columns of 12 to 12", false, 12, 0, 18, 0, 12, "............"},
        {"12 rows of 8 to 8, turned", true, 8, 8, -12, 0, 8, "........"},
    };

    for (size_t index = 0; index < sizeof(axes) / sizeof(axes[0]); index++) {
        const AxisStretch *axis = &axes[index];
        size_t length = strlen(axis->shows);
        GfxSurface destination;
        GfxSurface from;
        GfxSource source = {&from, false, BLACK, WHITE, WHITE};
        GfxStretch stretch = {.destination = &destination,
                              .x = axis->rows ? 0 : axis->to,
                              .y = axis->rows ? axis->to : 0,
                              .width = axis->rows ? 1 : axis->to_extent,
                              .height = axis->rows ? axis->to_extent : 1,
                              .source = &source,
                              .source_x = axis->rows ? 0 : axis->from,
                              .source_y = axis->rows ? axis->from : 0,
                              .source_width = axis->rows ? 1 : axis->from_extent,
                              .source_height = axis->rows ? axis->from_extent : 1,
                              .rop = 0xCC,
                              .mode = GFX_STRETCH_DELETESCANS};
        char shows[64];

        make_surface(&from, source_pixels, axis->rows ? 1U : (uint32_t) axis->size,
                     axis->rows ? (uint32_t) axis->size : 1U);
        for (int32_t i = 0; i < axis->size; i++) {
            source_pixels[i] = (uint32_t) i;
        }
        make_surface(&destination, pixels, axis->rows ? 1U : (uint32_t) length,
                     axis->rows ? (uint32_t) length : 1U);
        fill(&destination, WHITE);
        stretch.clip = gfx_surface_bounds(&destination);
        gfx_stretch(&stretch);
        for (size_t i = 0; i < length; i++) {
            shows[i] =
                pixels[i] == WHITE ? '.' : "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ"[pixels[i] % 36U];
        }
        shows[length] = '\0';
        host_expect_string(axis->name, shows, axis->shows);
    }
}

/* A ratio of Q66GDI's: a row or a column of so many pixels stretched to so many. */
typedef struct
{
    bool rows;
    int32_t from;
    int32_t to;
    /* The source pixel each of the destination's shows, kept (COLORONCOLOR), in base 36. */
    const char *kept;
    /* Where each one's group begins and how many it has, put together (BLACKONWHITE). */
    const char *first;
    const char *count;
} StretchRatio;

/* What the destination's pixels show, each a digit: a pixel's number, or its cleared bits' lowest
 * or count. */
static void ratio_shown(const StretchRatio *ratio, uint32_t mode, char *first, char *count)
{
    static const char digits[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    GfxSurface destination;
    GfxSurface from;
    GfxSource source = {&from, false, BLACK, WHITE, WHITE};
    GfxStretch stretch = {.destination = &destination,
                          .width = ratio->rows ? 1 : ratio->to,
                          .height = ratio->rows ? ratio->to : 1,
                          .source = &source,
                          .source_width = ratio->rows ? 1 : ratio->from,
                          .source_height = ratio->rows ? ratio->from : 1,
                          .rop = 0xCC,
                          .mode = mode};

    make_surface(&from, source_pixels, (uint32_t) stretch.source_width,
                 (uint32_t) stretch.source_height);
    for (int32_t i = 0; i < ratio->from; i++) {
        source_pixels[i] = WHITE & ~(1U << i);
    }
    make_surface(&destination, pixels, (uint32_t) stretch.width, (uint32_t) stretch.height);
    fill(&destination, BLACK);
    stretch.clip = gfx_surface_bounds(&destination);
    gfx_stretch(&stretch);
    for (int32_t i = 0; i < ratio->to; i++) {
        uint32_t cleared = ~pixels[i] & WHITE;

        first[i] = digits[(uint32_t) __builtin_ctz(cleared | (1U << 24)) % 36U];
        count[i] = digits[(uint32_t) __builtin_popcount(cleared)];
    }
    first[ratio->to] = '\0';
    count[ratio->to] = '\0';
}

/* Every ratio Q66GDI stretched a row and a column by, growing and shrinking. */
static void test_stretch_ratios(void)
{
    /* clang-format off */
    static const StretchRatio ratios[] = {
        {false, 2, 1, "0", "0", "1"},
        {false, 3, 1, "2", "0", "3"},
        {false, 4, 1, "3", "0", "4"},
        {false, 5, 1, "4", "0", "5"},
        {false, 7, 1, "6", "0", "7"},
        {false, 3, 2, "01", "01", "11"},
        {false, 4, 2, "13", "02", "22"},
        {false, 5, 2, "24", "03", "32"},
        {false, 6, 2, "25", "03", "33"},
        {false, 7, 2, "36", "04", "43"},
        {false, 9, 2, "48", "05", "54"},
        {false, 5, 3, "134", "024", "221"},
        {false, 7, 3, "246", "035", "322"},
        {false, 7, 4, "1346", "0245", "2212"},
        {false, 9, 4, "1468", "0257", "2322"},
        {false, 10, 7, "1235689", "0234679", "2112121"},
        {false, 12, 5, "2469B", "0357A", "32232"},
        {false, 12, 7, "134689B", "024579A", "2212212"},
        {false, 2, 3, "011", "011", "111"},
        {false, 2, 5, "00011", "00011", "11111"},
        {false, 3, 5, "00112", "00112", "11111"},
        {false, 3, 7, "0001122", "0001122", "1111111"},
        {false, 4, 7, "0011233", "0011233", "1111111"},
        {false, 5, 12, "000112233344", "000112233344", "111111111111"},
        {false, 5, 5, "01234", "01234", "11111"},
        {true, 2, 1, "0", "0", "1"},
        {true, 3, 1, "2", "0", "3"},
        {true, 4, 1, "3", "0", "4"},
        {true, 5, 1, "4", "0", "5"},
        {true, 7, 1, "6", "0", "7"},
        {true, 3, 2, "01", "01", "11"},
        {true, 4, 2, "13", "02", "22"},
        {true, 5, 2, "14", "02", "23"},
        {true, 6, 2, "25", "03", "33"},
        {true, 7, 2, "26", "03", "34"},
        {true, 9, 2, "38", "04", "45"},
        {true, 5, 3, "124", "023", "212"},
        {true, 7, 3, "146", "025", "232"},
        {true, 7, 4, "1246", "0235", "2122"},
        {true, 9, 4, "1368", "0247", "2232"},
        {true, 10, 7, "0235689", "0134679", "1212121"},
        {true, 12, 5, "1469B", "0257A", "23232"},
        {true, 12, 7, "124689B", "023579A", "2122212"},
        {true, 2, 3, "011", "011", "111"},
        {true, 2, 5, "00111", "00111", "11111"},
        {true, 3, 5, "00122", "00122", "11111"},
        {true, 3, 7, "0011122", "0011122", "1111111"},
        {true, 4, 7, "0012233", "0012233", "1111111"},
        {true, 5, 12, "001112233344", "001112233344", "111111111111"},
        {true, 5, 5, "01234", "01234", "11111"},
    };
    /* clang-format on */

    for (size_t index = 0; index < sizeof(ratios) / sizeof(ratios[0]); index++) {
        const StretchRatio *ratio = &ratios[index];
        char first[40];
        char count[40];
        char what[64];

        snprintf(what, sizeof(what), "%d %s to %d", (int) ratio->from,
                 ratio->rows ? "rows" : "columns", (int) ratio->to);
        ratio_shown(ratio, GFX_STRETCH_DELETESCANS, first, count);
        host_expect_string(what, first, ratio->kept);
        ratio_shown(ratio, GFX_STRETCH_ANDSCANS, first, count);
        host_expect_string(what, first, ratio->first);
        host_expect_string(what, count, ratio->count);
    }
}

/* ---- PatBlt and brush origins ----------------------------------------------- */

static void patblt(GfxSurface *surface, GfxRect rect, const GfxBrush *brush, uint8_t rop)
{
    GfxBlt blt = {surface, false, rect, gfx_surface_bounds(surface), NULL, 0, 0, brush, rop};

    gfx_blt(&blt);
}

static void test_patblt(void)
{
    GfxSurface square;
    GfxBrush red;
    GfxBrush blue;
    GfxBrush pattern;

    make_surface(&square, pixels, 8, 8);
    fill(&square, BLACK);
    gfx_brush_solid(&red, GFX_RGB(255, 0, 0));
    gfx_brush_solid(&blue, GFX_RGB(0, 0, 255));
    patblt(&square, gfx_rect(0, 0, 8, 8), &red, 0xF0);
    patblt(&square, gfx_rect(0, 0, 4, 8), &blue, 0x5A);
    patblt(&square, gfx_rect(0, 4, 8, 6), &blue, 0x55);
    patblt(&square, gfx_rect(6, 0, 8, 2), &blue, 0x00);
    patblt(&square, gfx_rect(6, 6, 8, 8), &blue, 0xFF);
    /* PatBlt(2, 6, -2, -2) covers columns 0 and 1 of rows 4 and 5. */
    patblt(&square, gfx_rect(0, 4, 2, 6), &blue, 0xF0);
    expect_strip("ops", &square);

    pattern.patterned = true;
    for (uint32_t y = 0; y < 8; y++) {
        for (uint32_t x = 0; x < 8; x++) {
            pattern.cells[y * 8 + x] = vga[(x + y * 3) % 16];
        }
    }
    pattern.origin_x = 0;
    pattern.origin_y = 0;
    patblt(&square, gfx_rect(0, 0, 8, 8), &pattern, 0xF0);
    expect_strip("org00", &square);
    /* An origin set while the brush is selected waits for the next realization. */
    expect_strip("org35", &square);
    pattern.origin_x = 3;
    pattern.origin_y = 5;
    patblt(&square, gfx_rect(0, 0, 8, 8), &pattern, 0xF0);
    expect_strip("org35u", &square);
}

/* ---- DIBs ------------------------------------------------------------------- */

static uint32_t crc32(uint32_t crc, const uint8_t *bytes, size_t length)
{
    crc = ~crc;
    for (size_t index = 0; index < length; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    return ~crc;
}

static void test_getdib(void)
{
    static const uint32_t depths[4] = {1, 4, 8, 24};
    GfxSurface bitmap;

    make_surface(&bitmap, pixels, 8, 4);
    for (uint32_t y = 0; y < 4; y++) {
        for (uint32_t x = 0; x < 8; x++) {
            set_pixel(&bitmap, x, y, vga[(x + y * 8) % 16]);
        }
    }
    for (size_t index = 0; index < 4; index++) {
        uint32_t bits = depths[index];
        GfxColor table[GFX_DIB_TABLE_MAX];
        uint32_t count = gfx_dib_default_table(bits, table);
        GfxRowFormat format = {bits, table, count, GfxFieldsNone};
        uint32_t stride = gfx_dib_stride(8, bits);
        uint8_t out[4 * 32];
        uint8_t quads[GFX_DIB_TABLE_MAX * 4];
        char name[8];
        char what[96];

        memset(out, 0, sizeof(out));
        /* Bottom-up: the DIB's first row is the bitmap's last. */
        for (uint32_t row = 0; row < 4; row++) {
            for (uint32_t x = 0; x < 8; x++) {
                gfx_row_write(out + row * stride, x, &format,
                              gfx_surface_read(&bitmap, x, 3U - row));
            }
        }
        for (uint32_t entry = 0; entry < count; entry++) {
            quads[entry * 4] = (uint8_t) GFX_COLOR_BLUE(table[entry]);
            quads[entry * 4 + 1] = (uint8_t) GFX_COLOR_GREEN(table[entry]);
            quads[entry * 4 + 2] = (uint8_t) GFX_COLOR_RED(table[entry]);
            quads[entry * 4 + 3] = 0;
        }
        snprintf(name, sizeof(name), "g%02u", bits);

        const char *line = find_line("getdib", name);

        snprintf(what, sizeof(what), "getdib %s: pixels' CRC", name);
        host_expect_u32(what, crc32(0, out, stride * 4U), hex_field(line, "crc"));
        snprintf(what, sizeof(what), "getdib %s: table's CRC", name);
        host_expect_u32(what, crc32(0, quads, count * 4U), hex_field(line, "tcrc"));

        /* And back: every pixel reads as the colour it was. */
        bool round_trip = true;

        for (uint32_t x = 0; x < 8; x++) {
            GfxColor want = gfx_surface_read(&bitmap, x, 3);

            if (bits >= 4 && gfx_row_read(out, x, &format) != want) {
                round_trip = false;
            }
        }
        snprintf(what, sizeof(what), "getdib %s: colours read back", name);
        host_expect(what, round_trip);
    }
}

/* A 4x2 four-bit DIB of indexes 1..8 with the VGA colours as its table (the probe's q34_dib4). */
static void dib4_surface(GfxSurface *surface)
{
    static const uint8_t bits[8] = {0x12, 0x34, 0, 0, 0x56, 0x78, 0, 0};
    GfxRowFormat format = {4, vga, 16, GfxFieldsNone};

    make_surface(surface, source_pixels, 4, 2);
    for (uint32_t row = 0; row < 2; row++) {
        for (uint32_t x = 0; x < 4; x++) {
            set_pixel(surface, x, 1U - row, gfx_row_read(bits + row * 4U, x, &format));
        }
    }
}

static void test_dib_blits(void)
{
    GfxSurface target;
    GfxSurface dib;
    GfxSource source = {&dib, false, BLACK, WHITE, WHITE};

    dib4_surface(&dib);
    make_surface(&target, pixels, 8, 4);

    fill(&target, WHITE);
    GfxBlt blt = {&target, false, gfx_rect(2, 1, 6, 3), gfx_rect(0, 0, 8, 4), &source, -2, -1,
                  NULL,    0xCC};

    gfx_blt(&blt);
    expect_strip("todev", &target);

    fill(&target, WHITE);
    GfxStretch stretch = {&target, false, 0, 0, 8,    4,    gfx_rect(0, 0, 8, 4), &source,
                          0,       0,     4, 2, NULL, 0xCC, GFX_STRETCH_ANDSCANS};

    gfx_stretch(&stretch);
    expect_strip("sdib", &target);

    fill(&target, WHITE);
    stretch.x = 7;
    stretch.width = -8;
    stretch.rop = 0x66;
    gfx_stretch(&stretch);
    expect_strip("sdibmx", &target);
}

static void test_rows(void)
{
    uint8_t row[8] = {0x00, 0x7C, 0, 0, 0, 0, 0, 0};
    GfxRowFormat five = {16, NULL, 0, GfxFieldsNone};

    host_expect_u32("row: 5-5-5 red reads 255", gfx_row_read(row, 0, &five), GFX_RGB(255, 0, 0));
    row[0] = 0x08;
    row[1] = 0x01;
    host_expect_u32("row: 5-5-5 channels read times 8", gfx_row_read(row, 0, &five),
                    GFX_RGB(0, 64, 64));

    /* BI_BITFIELDS sections: SetPixel and GetPixel through each mask set (Q52BMP2 fields). */
    GfxRowFormat f565 = {16, NULL, 0, GfxFields565};
    GfxRowFormat f555 = {16, NULL, 0, GfxFields555};
    GfxRowFormat f888 = {32, NULL, 0, GfxFields888};
    uint8_t fields[8];

    memset(fields, 0, sizeof(fields));
    gfx_row_write(fields, 0, &f565, GFX_RGB(255, 0, 0));
    gfx_row_write(fields, 3, &f565, GFX_RGB(0x84, 0x42, 0x21));
    host_expect("row: 5-6-5 stores red and 0x844221 as Windows 95",
                fields[0] == 0x00 && fields[1] == 0xF8 && fields[6] == 0x03 && fields[7] == 0x82);
    host_expect_u32("row: 5-6-5 reads red back pure", gfx_row_read(fields, 0, &f565),
                    GFX_RGB(255, 0, 0));
    host_expect_u32("row: 5-6-5 reads the middle of a step", gfx_row_read(fields, 3, &f565),
                    GFX_RGB(0x88, 0x44, 0x20));
    memset(fields, 0, sizeof(fields));
    gfx_row_write(fields, 1, &f555, GFX_RGB(0, 255, 0));
    gfx_row_write(fields, 3, &f555, GFX_RGB(0x84, 0x42, 0x21));
    host_expect("row: 5-5-5 fields store green and 0x844221 as Windows 95",
                fields[2] == 0xE0 && fields[3] == 0x03 && fields[6] == 0xE3 && fields[7] == 0x40);
    host_expect_u32("row: 5-5-5 fields read the middle of a step", gfx_row_read(fields, 3, &f555),
                    GFX_RGB(0x88, 0x40, 0x20));
    memset(fields, 0, sizeof(fields));
    gfx_row_write(fields, 0, &f888, GFX_RGB(0x84, 0x42, 0x21));
    host_expect_u32("row: 8-8-8 fields keep a colour", gfx_row_read(fields, 0, &f888),
                    GFX_RGB(0x84, 0x42, 0x21));
    host_expect_u32("ddb: 13 pixels at 24 bits take 40 bytes", gfx_ddb_stride(13, 24), 40);
    host_expect_u32("ddb: 13 pixels at 1 bit take 2 bytes", gfx_ddb_stride(13, 1), 2);
    host_expect_u32("ddb: 13 pixels at 8 bits take 14 bytes", gfx_ddb_stride(13, 8), 14);
    host_expect_u32("dib: 8 pixels at 24 bits take 24 bytes", gfx_dib_stride(8, 24), 24);
    host_expect_u32("dib: 8 pixels at 1 bit take 4 bytes", gfx_dib_stride(8, 1), 4);
}

/*
 * The system's bitmaps at Windows 95's sizes and depths, none for the ids it
 * refused; the size grip's pixels are Windows 95's own (Q34BMP obm).
 */
static void test_obm(void)
{
    static const struct
    {
        const char *name;
        uint32_t id;
        bool crc_held;
    } obms[] = {
        {"close", 32754, false},    {"uparrow", 32753, true},  {"dnarrow", 32752, true},
        {"rgarrow", 32751, true},   {"lfarrow", 32750, true},  {"reduce", 32749, true},
        {"zoom", 32748, true},      {"restore", 32747, true},  {"reduced", 32746, true},
        {"zoomd", 32745, true},     {"restored", 32744, true}, {"uparrowd", 32743, true},
        {"dnarrowd", 32742, true},  {"rgarrowd", 32741, true}, {"lfarrowd", 32740, true},
        {"mnarrow", 32739, true},   {"combo", 32738, true},    {"uparrowi", 32737, true},
        {"dnarrowi", 32736, true},  {"rgarrowi", 32735, true}, {"lfarrowi", 32734, true},
        {"size", 32766, true},      {"btsize", 32761, true},   {"check", 32760, true},
        {"checkbox", 32759, false}, {"btncorn", 32758, false}, {"oldclose", 32767, false},
        {"none", 32700, false},
    };
    static uint32_t storage[64 * 64];

    for (size_t index = 0; index < sizeof(obms) / sizeof(obms[0]); index++) {
        const char *line = find_line("obm", obms[index].name);
        char size[32];
        char bits[8];
        char what[96];
        uint32_t width = 0;
        uint32_t height = 0;
        bool mono = false;
        bool known = gui_obm_shape(obms[index].id, &width, &height, &mono);

        if (line == NULL || !field(line, "size", size, sizeof(size))) {
            snprintf(what, sizeof(what), "obm %s: none, as on Windows 95", obms[index].name);
            host_expect(what, line != NULL && !known);
            continue;
        }

        uint32_t want_width = (uint32_t) strtoul(size, NULL, 10);
        uint32_t want_height = (uint32_t) strtoul(strchr(size, ',') + 1, NULL, 10);

        field(line, "bpp", bits, sizeof(bits));
        snprintf(what, sizeof(what), "obm %s: Windows 95's size and depth", obms[index].name);
        host_expect(what, known && width == want_width && height == want_height &&
                              mono == (strcmp(bits, "1") == 0));
        if (!obms[index].crc_held || !known) {
            continue;
        }

        GfxSurface surface;
        uint32_t crc = 0;
        uint8_t row[64 * 3];

        gfx_surface_init(&surface, storage, width, height, width * 4U, gfx_format_xrgb8888());
        gui_obm_draw(&surface, obms[index].id);
        /* q34_sum: 24-bit rows, the bottom one first. */
        for (uint32_t y = 0; y < height; y++) {
            for (uint32_t x = 0; x < width; x++) {
                GfxColor color = gfx_surface_read(&surface, x, height - 1U - y);

                row[x * 3] = (uint8_t) GFX_COLOR_BLUE(color);
                row[x * 3 + 1] = (uint8_t) GFX_COLOR_GREEN(color);
                row[x * 3 + 2] = (uint8_t) GFX_COLOR_RED(color);
            }
            crc = crc32(crc, row, width * 3U);
        }
        snprintf(what, sizeof(what), "obm %s: Windows 95's pixels", obms[index].name);
        host_expect_u32(what, crc, hex_field(line, "crc"));
    }
}

/*
 * CARDS.DLL's card backs, 71 by 96, shrunk to 33 by 62 in Solitaire's Select
 * Card Back box with ANDSCANS: each destination pixel's first source column
 * and row, as run 4's shot L06 shows them (every pixel of the twelve backs
 * comes out of these groups).
 */
static void test_card_back_span(void)
{
    /* clang-format off */
    static const uint32_t columns[33] = {
        0, 2, 4, 6, 9, 11, 13, 15, 17, 19, 22, 24, 26, 28, 30, 32, 34,
        37, 39, 41, 43, 45, 47, 50, 52, 54, 56, 58, 60, 62, 65, 67, 69,
    };
    static const uint32_t rows[62] = {
        0, 2, 3, 5, 6, 8, 9, 11, 12, 14, 15, 17, 19, 20, 22, 23, 25, 26, 28, 29, 31,
        33, 34, 36, 37, 39, 40, 42, 43, 45, 46, 48, 50, 51, 53, 54, 56, 57, 59, 60, 62,
        63, 65, 67, 68, 70, 71, 73, 74, 76, 77, 79, 81, 82, 84, 85, 87, 88, 90, 91, 93, 94,
    };
    /* clang-format on */
    bool columns_match = true;
    bool rows_match = true;
    uint32_t covered = 0;
    uint32_t first;
    uint32_t count;

    for (uint32_t index = 0; index < 33; index++) {
        gfx_stretch_span(index, 33, 71, false, &first, &count);
        columns_match = columns_match && first == columns[index] &&
                        first + count == (index < 32 ? columns[index + 1] : 71U);
    }
    for (uint32_t index = 0; index < 62; index++) {
        gfx_stretch_span(index, 62, 96, true, &first, &count);
        rows_match = rows_match && first == rows[index] &&
                     first + count == (index < 61 ? rows[index + 1] : 96U);
        covered += count;
    }
    host_expect("a card back's columns shrink 71 to 33 as Windows 95's", columns_match);
    host_expect("and its rows 96 to 62", rows_match && covered == 96);
}

/* RLE8 and RLE4 streams: runs, absolute runs and their padding, the escapes, the clipping. */
static void test_rle(void)
{
    static const uint8_t stream8[] = {3, 5, 0, 0, 0, 3, 1, 2, 3, 0, 0, 2, 0, 1, 2, 7, 0, 1};
    static const uint8_t rows8[] = {5, 5, 5, 0, 1, 2, 3, 0, 0, 0, 0, 7};
    static const uint8_t stream4[] = {5, 0x12, 0, 0, 0, 3, 0x34, 0x50, 0, 1};
    static const uint8_t rows4[] = {0x12, 0x12, 0x10, 0x00, 0x34, 0x50, 0x00, 0x00};
    static const uint8_t cut_run[] = {3};
    static const uint8_t cut_absolute[] = {0, 5, 1, 2};
    uint8_t out[12];

    memset(out, 0, sizeof(out));
    host_expect("RLE8 decodes", gfx_rle_decode(stream8, sizeof(stream8), 8, 4, 3, out, 4));
    host_expect("RLE8's rows, bottom first", memcmp(out, rows8, sizeof(rows8)) == 0);

    memset(out, 0, sizeof(out));
    host_expect("RLE4 decodes", gfx_rle_decode(stream4, sizeof(stream4), 4, 5, 2, out, 4));
    host_expect("RLE4's rows, high nibble first", memcmp(out, rows4, sizeof(rows4)) == 0);

    host_expect("a stream cut inside a run is refused",
                !gfx_rle_decode(cut_run, sizeof(cut_run), 8, 4, 3, out, 4));
    host_expect("one cut inside an absolute run too",
                !gfx_rle_decode(cut_absolute, sizeof(cut_absolute), 8, 4, 3, out, 4));
}

/* How many of a brush's 64 cells are white, and whether each is as @p white says. */
static uint32_t white_cells(const GfxBrush *brush, bool (*white)(uint32_t x, uint32_t y),
                            bool *as_said)
{
    uint32_t count = 0;

    *as_said = true;
    for (uint32_t y = 0; y < GFX_PATTERN_SIZE; y++) {
        for (uint32_t x = 0; x < GFX_PATTERN_SIZE; x++) {
            bool lit = brush->cells[y * GFX_PATTERN_SIZE + x] == GFX_RGB(0xFF, 0xFF, 0xFF);

            count += lit ? 1U : 0U;
            *as_said = *as_said && (white == NULL || lit == white(x, y));
        }
    }

    return count;
}

static bool quarter(uint32_t x, uint32_t y)
{
    return (x + 2U * y) % 4U == 0U;
}

static bool three_quarters(uint32_t x, uint32_t y)
{
    return (x + 2U * y) % 4U != 2U;
}

static bool half(uint32_t x, uint32_t y)
{
    return (x + y) % 2U == 0U;
}

/* The seven cells the ordered dither lights first. */
static bool first_seven(uint32_t x, uint32_t y)
{
    return (x == 0 && y == 0) || (x == 4 && y == 4) || (x == 4 && y == 0) || (x == 0 && y == 4) ||
           (x == 2 && y == 2) || (x == 6 && y == 6) || (x == 6 && y == 2);
}

/*
 * Solid colours on a monochrome surface, as Paint's black-and-white colour
 * box showed Windows 95 realizing them (PA35) and Q100GSHP's red and blue:
 * (I + 1) / 4 cells white in the ordered dither's order, the quarter and
 * three quarters on the diagonals.
 */
static void test_dithered(void)
{
    static const struct
    {
        uint32_t grey;
        uint32_t white;
    } paint[] = {{0, 0},    {9, 2},    {18, 4},   {27, 7},   {37, 9},   {46, 11},  {55, 14},
                 {63, 16},  {73, 18},  {82, 20},  {92, 23},  {101, 25}, {110, 27}, {119, 30},
                 {255, 64}, {250, 62}, {242, 60}, {212, 53}, {201, 50}, {191, 48}, {182, 45},
                 {159, 40}, {128, 32}, {173, 43}, {164, 41}, {155, 39}, {146, 36}, {137, 34}};
    GfxBrush brush;
    bool as_said;
    bool all = true;

    for (uint32_t index = 0; index < sizeof(paint) / sizeof(paint[0]); index++) {
        uint32_t grey = paint[index].grey;

        gfx_brush_dithered(&brush, GFX_RGB(grey, grey, grey));
        all = all && white_cells(&brush, NULL, &as_said) == paint[index].white;
    }
    host_expect("Paint's 28 greys light as many cells as PA35's", all);

    gfx_brush_dithered(&brush, GFX_RGB(27, 27, 27));
    host_expect_u32("a few: the dither's first", white_cells(&brush, first_seven, &as_said), 7);
    host_expect("in its order", as_said);
    gfx_brush_dithered(&brush, GFX_RGB(63, 63, 63));
    host_expect_u32("a quarter", white_cells(&brush, quarter, &as_said), 16);
    host_expect("on the diagonals", as_said);
    gfx_brush_dithered(&brush, GFX_RGB(128, 128, 128));
    host_expect_u32("half", white_cells(&brush, half, &as_said), 32);
    host_expect("a checkerboard", as_said);
    gfx_brush_dithered(&brush, GFX_RGB(191, 191, 191));
    host_expect_u32("three quarters", white_cells(&brush, three_quarters, &as_said), 48);
    host_expect("on the diagonals too", as_said);
    gfx_brush_dithered(&brush, GFX_RGB(0xFF, 0, 0));
    host_expect_u32("red, a quarter as Q100GSHP's", white_cells(&brush, quarter, &as_said), 16);
    host_expect("red's diagonals", as_said);
    gfx_brush_dithered(&brush, GFX_RGB(0, 0, 0xFF));
    host_expect_u32("blue the same", white_cells(&brush, quarter, &as_said), 16);
}

/* ---- every operation, by its definition ------------------------------------- */

/* Wider than two of gfx_blt's runs of pixels and a part of a third. */
#define PLAIN_WIDTH 150
#define PLAIN_HEIGHT 7
#define PLAIN_ROUNDS 24

static uint32_t plain_pixels[2][PLAIN_WIDTH * PLAIN_HEIGHT];
static uint32_t plain_before[2][PLAIN_WIDTH * PLAIN_HEIGHT];
static uint32_t plain_seed;

static uint32_t plain_random(uint32_t below)
{
    plain_seed = plain_seed * 1103515245U + 12345U;

    return (plain_seed >> 16) % below;
}

/* Any colour, and black, white and one other often enough for the rules that look for them. */
static GfxColor plain_color(void)
{
    static const GfxColor often[3] = {BLACK, WHITE, GFX_RGB(0x12, 0x80, 0xEE)};
    uint32_t which = plain_random(6);

    return which < 3 ? often[which] : plain_random(0x10000) << 8 ^ plain_random(0x10000);
}

/* A bit of the result is the bit of the operation's index that its inputs' bits name. */
static GfxColor defined_rop(uint8_t index, GfxColor pattern, GfxColor source, GfxColor destination)
{
    GfxColor result = 0;

    for (uint32_t inputs = 0; inputs < 8; inputs++) {
        if ((index >> inputs & 1U) != 0) {
            result |= ((inputs & 4U) != 0 ? pattern : ~pattern) &
                      ((inputs & 2U) != 0 ? source : ~source) &
                      ((inputs & 1U) != 0 ? destination : ~destination);
        }
    }

    return result & 0x00FFFFFFU;
}

/* A source pixel as a destination of one kind or the other takes it (Q34BMP, Q100MONO). */
static GfxColor defined_source(const GfxSource *source, GfxColor color, bool destination_mono)
{
    bool white = gfx_mono_is_white(color);

    if (source->mono) {
        return destination_mono ? (white ? WHITE : BLACK) : (white ? source->one : source->zero);
    }
    if (!destination_mono) {
        return color;
    }
    if (source->to_mono == GfxMonoKey) {
        white = color == source->key;
    } else if (source->to_mono == GfxMonoSum) {
        white = GFX_COLOR_RED(color) + GFX_COLOR_GREEN(color) + GFX_COLOR_BLUE(color) >=
                GFX_MONO_SUM_THRESHOLD;
    }

    return white ? WHITE : BLACK;
}

static bool holds(GfxRect rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/* What an operation leaves at (x, y) of @p to, for a source pixel as the destination takes it. */
static uint32_t defined_pixel(const GfxSurface *to, int32_t x, int32_t y, uint8_t rop,
                              const GfxBrush *brush, GfxColor source, bool destination_mono)
{
    GfxColor pattern = brush != NULL ? gfx_brush_at(brush, x, y) : BLACK;

    if (destination_mono) {
        pattern = gfx_mono_is_white(pattern) ? WHITE : BLACK;
    }

    GfxColor result =
        defined_rop(rop, pattern, source, gfx_surface_read(to, (uint32_t) x, (uint32_t) y));

    if (destination_mono) {
        result = gfx_mono_is_white(result) ? WHITE : BLACK;
    }

    return gfx_surface_pack(to, result);
}

/* What a blit leaves at (x, y), from the pixels as they were before it: @p to and @p from. */
static uint32_t defined_blt(const GfxBlt *blt, const GfxSurface *to, const GfxSurface *from,
                            int32_t x, int32_t y)
{
    uint32_t stored = gfx_surface_row(to, (uint32_t) y)[x];
    GfxColor source = BLACK;

    if (!holds(blt->rect, x, y) || !holds(blt->clip, x, y)) {
        return stored;
    }
    if (blt->source != NULL && gfx_rop3_uses_source(blt->rop)) {
        if (!holds(gfx_surface_bounds(from), x + blt->source_dx, y + blt->source_dy)) {
            return stored;
        }
        source = defined_source(blt->source,
                                gfx_surface_read(from, (uint32_t) (x + blt->source_dx),
                                                 (uint32_t) (y + blt->source_dy)),
                                blt->destination_mono);
    }

    return defined_pixel(to, x, y, blt->rop, blt->brush, source, blt->destination_mono);
}

/* How far a coordinate is along an extent of either sign, or -1 outside it. */
static int32_t along(int32_t at, int32_t start, int32_t extent)
{
    int32_t index = extent < 0 ? start - at : at - start;

    return index < (extent < 0 ? -extent : extent) ? index : -1;
}

/* One end of an extent of either sign: its lowest or its highest pixel. */
static int32_t end_of(int32_t start, int32_t extent, bool highest)
{
    if ((extent > 0) == highest) {
        return start + extent + (extent > 0 ? -1 : 1);
    }

    return start;
}

/* The pixel of an axis's smaller side that pixel @p index of the larger one goes with. */
static int32_t goes_with(int32_t index, int32_t smaller, int32_t larger, bool rows)
{
    int32_t sum = index * smaller + smaller / 2 - (rows ? 0 : 1);

    return sum > 0 ? sum / larger : 0;
}

/* Whether an axis's sizes are at most one pixel apart, and neither is turned. */
static bool as_large(int32_t extent, int32_t source_extent)
{
    return (extent < 0) == (source_extent < 0) && abs(extent - source_extent) <= 1;
}

/*
 * The source pixels of one of a stretch's along an axis, from @p first_out
 * to @p last_out in the order they are gone over: columns from the
 * destination's left, rows from the source's top. False where none is on the
 * surface.
 */
static bool defined_group(int32_t at, int32_t start, int32_t extent, int32_t source,
                          int32_t source_extent, int32_t size, bool rows, bool copied,
                          int32_t *first_out, int32_t *last_out)
{
    bool turned = (extent < 0) != (source_extent < 0);
    /* The end of the source that is gone over first, and where it lands. */
    int32_t from = end_of(source, source_extent, !rows && turned);
    int32_t lands = end_of(start, extent, rows && turned);
    int32_t step = !rows && turned ? -1 : 1;
    int32_t index = abs(at - lands);
    int32_t first = -1;
    int32_t last = -1;

    for (int32_t i = 0; i < abs(source_extent); i++) {
        bool among = copied ? i == index || (i < index && i == abs(source_extent) - 1)
                     : abs(source_extent) > abs(extent)
                         ? goes_with(i, abs(extent), abs(source_extent), rows) == index
                         : goes_with(index, abs(source_extent), abs(extent), rows) == i;

        if (among) {
            first = first < 0 ? i : first;
            last = i;
        }
    }
    *first_out = from + step * first;
    *last_out = from + step * last;
    /* One pixel past the edge, turned round, is the edge's. */
    if (turned && (*first_out == -1 || *first_out == size)) {
        *first_out = *first_out < 0 ? 0 : size - 1;
        *last_out = *first_out;
    }

    return *first_out >= 0 && *first_out < size && *last_out >= 0 && *last_out < size;
}

/* Whether a source to be shrunk along an axis reaches past its surface, which draws nothing. */
static bool shrinks_past(int32_t extent, int32_t source, int32_t source_extent, int32_t size)
{
    return abs(source_extent) > abs(extent) && (end_of(source, source_extent, false) < 0 ||
                                                end_of(source, source_extent, true) >= size);
}

/*
 * What a stretch leaves at (x, y): of its group of source pixels all ANDed
 * or ORed, or the last of them; with none there, what it was.
 */
static uint32_t defined_stretch(const GfxStretch *stretch, const GfxSurface *to,
                                const GfxSurface *from, int32_t x, int32_t y)
{
    bool joined = stretch->mode == GFX_STRETCH_ANDSCANS || stretch->mode == GFX_STRETCH_ORSCANS;
    bool copied = as_large(stretch->width, stretch->source_width) &&
                  as_large(stretch->height, stretch->source_height);
    int32_t width = (int32_t) from->width;
    int32_t height = (int32_t) from->height;
    GfxColor source = BLACK;
    int32_t columns[2];
    int32_t rows[2];

    if (along(x, stretch->x, stretch->width) < 0 || along(y, stretch->y, stretch->height) < 0 ||
        !holds(stretch->clip, x, y)) {
        return gfx_surface_row(to, (uint32_t) y)[x];
    }
    if (stretch->source == NULL || !gfx_rop3_uses_source(stretch->rop)) {
        return defined_pixel(to, x, y, stretch->rop, stretch->brush, BLACK,
                             stretch->destination_mono);
    }
    if (stretch->source_width == stretch->width && stretch->source_height == stretch->height) {
        columns[0] = stretch->source_x + x - stretch->x;
        rows[0] = stretch->source_y + y - stretch->y;
        if (!holds(gfx_surface_bounds(from), columns[0], rows[0])) {
            return gfx_surface_row(to, (uint32_t) y)[x];
        }
        source = gfx_surface_read(from, (uint32_t) columns[0], (uint32_t) rows[0]);
    } else {
        if (shrinks_past(stretch->width, stretch->source_x, stretch->source_width, width) ||
            shrinks_past(stretch->height, stretch->source_y, stretch->source_height, height) ||
            !defined_group(x, stretch->x, stretch->width, stretch->source_x, stretch->source_width,
                           width, false, copied, &columns[0], &columns[1]) ||
            !defined_group(y, stretch->y, stretch->height, stretch->source_y,
                           stretch->source_height, height, true, copied, &rows[0], &rows[1])) {
            return gfx_surface_row(to, (uint32_t) y)[x];
        }
        source = gfx_surface_read(from, (uint32_t) columns[1], (uint32_t) rows[1]);
        for (int32_t j = rows[0]; joined && j <= rows[1]; j++) {
            for (int32_t i = columns[0] < columns[1] ? columns[0] : columns[1];
                 i <= (columns[0] < columns[1] ? columns[1] : columns[0]); i++) {
                GfxColor color = gfx_surface_read(from, (uint32_t) i, (uint32_t) j);

                source = stretch->mode == GFX_STRETCH_ANDSCANS ? source & color : source | color;
            }
        }
    }

    return defined_pixel(to, x, y, stretch->rop, stretch->brush,
                         defined_source(stretch->source, source, stretch->destination_mono),
                         stretch->destination_mono);
}

/* Two surfaces of random pixels, as they are and as they were, with a source's rules and a brush.
 */
typedef struct
{
    GfxSurface surfaces[2];
    GfxSurface before[2];
    GfxSource source;
    GfxBrush brush;
} RandomScene;

static void random_scene(RandomScene *scene)
{
    static const GfxFormat formats[3] = {{32, {16, 8}, {8, 8}, {0, 8}},
                                         {32, {0, 8}, {8, 8}, {16, 8}},
                                         {32, {11, 5}, {5, 6}, {0, 5}}};
    static const gfx_mono_rule_t to_mono[3] = {GfxMonoKey, GfxMonoWeighted, GfxMonoSum};
    uint8_t rows[GFX_PATTERN_SIZE];

    scene->source.mono = plain_random(3) == 0;
    scene->source.zero = plain_color();
    scene->source.one = plain_color();
    scene->source.key = plain_color();
    scene->source.to_mono = to_mono[plain_random(3)];
    for (uint32_t which = 0; which < 2; which++) {
        const GfxFormat *format = &formats[plain_random(5) < 3 ? 0 : plain_random(3)];

        (void) gfx_surface_init(&scene->surfaces[which], plain_pixels[which], PLAIN_WIDTH,
                                PLAIN_HEIGHT, PLAIN_WIDTH * GFX_BYTES_PER_PIXEL, format);
        (void) gfx_surface_init(&scene->before[which], plain_before[which], PLAIN_WIDTH,
                                PLAIN_HEIGHT, PLAIN_WIDTH * GFX_BYTES_PER_PIXEL, format);
        for (uint32_t i = 0; i < PLAIN_WIDTH * PLAIN_HEIGHT; i++) {
            plain_pixels[which][i] = gfx_surface_pack(&scene->surfaces[which], plain_color());
        }
    }
    memcpy(plain_before, plain_pixels, sizeof(plain_before));
    for (uint32_t y = 0; y < GFX_PATTERN_SIZE; y++) {
        rows[y] = (uint8_t) plain_random(256);
    }
    if (plain_random(2) == 0) {
        gfx_brush_bits(&scene->brush, rows, plain_color(), plain_color());
    } else {
        gfx_brush_solid(&scene->brush, plain_color());
    }
    scene->brush.origin_x = (int32_t) plain_random(20) - 10;
    scene->brush.origin_y = (int32_t) plain_random(20) - 10;
}

/* A clip a little inside the surface or past it, now and then. */
static GfxRect random_clip(void)
{
    return gfx_rect((int32_t) plain_random(12) - 6, (int32_t) plain_random(3) - 1,
                    PLAIN_WIDTH + 6 - (int32_t) plain_random(12), PLAIN_HEIGHT);
}

/* Whether a random blit of the operation leaves what the definition says, everywhere. */
static bool blt_as_defined(uint8_t rop)
{
    RandomScene scene;
    bool same = true;

    random_scene(&scene);

    /* On one surface every other time, and then along one row every fourth. */
    uint32_t from = plain_random(2);
    int32_t down = plain_random(4) == 0 ? 0 : (int32_t) plain_random(9) - 4;
    int32_t left = (int32_t) plain_random(PLAIN_WIDTH) - 20;
    int32_t top = (int32_t) plain_random(PLAIN_HEIGHT) - 2;
    GfxBlt blt = {&scene.surfaces[0],
                  plain_random(4) == 0,
                  gfx_rect(left, top, left + (int32_t) plain_random(PLAIN_WIDTH + 30),
                           top + (int32_t) plain_random(PLAIN_HEIGHT + 3)),
                  random_clip(),
                  plain_random(8) == 0 ? NULL : &scene.source,
                  (int32_t) plain_random(180) - 90,
                  down,
                  plain_random(8) == 0 ? NULL : &scene.brush,
                  rop};

    scene.source.surface = &scene.surfaces[from];
    gfx_blt(&blt);
    for (int32_t y = 0; y < PLAIN_HEIGHT; y++) {
        for (int32_t x = 0; x < PLAIN_WIDTH; x++) {
            same = same && gfx_surface_row(&scene.surfaces[0], (uint32_t) y)[x] ==
                               defined_blt(&blt, &scene.before[0], &scene.before[from], x, y);
        }
    }

    return same && memcmp(plain_pixels[1], plain_before[1], sizeof(plain_pixels[1])) == 0;
}

/* An extent of a stretch, either way: some pixels, or as many as there are and more. */
static int32_t random_extent(uint32_t most)
{
    int32_t extent = 1 + (int32_t) plain_random(plain_random(3) == 0 ? 4 : most + 30);

    return plain_random(4) == 0 ? -extent : extent;
}

/* Whether a random stretch, one time in eight a mere copy, leaves what the definition says. */
static bool stretch_as_defined(uint8_t rop)
{
    RandomScene scene;
    bool same = true;
    bool copy = plain_random(8) == 0;

    random_scene(&scene);
    scene.source.surface = &scene.surfaces[1];

    GfxStretch stretch = {.destination = &scene.surfaces[0],
                          .destination_mono = plain_random(4) == 0,
                          .x = (int32_t) plain_random(PLAIN_WIDTH + 10) - 5,
                          .y = (int32_t) plain_random(PLAIN_HEIGHT + 2) - 1,
                          .width = random_extent(PLAIN_WIDTH),
                          .height = random_extent(PLAIN_HEIGHT),
                          .clip = random_clip(),
                          .source = plain_random(8) == 0 ? NULL : &scene.source,
                          .source_x = (int32_t) plain_random(PLAIN_WIDTH + 10) - 5,
                          .source_y = (int32_t) plain_random(PLAIN_HEIGHT + 2) - 1,
                          .brush = plain_random(8) == 0 ? NULL : &scene.brush,
                          .rop = rop,
                          .mode = GFX_STRETCH_ANDSCANS + plain_random(4)};

    stretch.source_width = copy ? stretch.width : random_extent(PLAIN_WIDTH);
    stretch.source_height = copy ? stretch.height : random_extent(PLAIN_HEIGHT);
    gfx_stretch(&stretch);
    for (int32_t y = 0; y < PLAIN_HEIGHT; y++) {
        for (int32_t x = 0; x < PLAIN_WIDTH; x++) {
            same = same && gfx_surface_row(&scene.surfaces[0], (uint32_t) y)[x] ==
                               defined_stretch(&stretch, &scene.before[0], &scene.before[1], x, y);
        }
    }

    return same && memcmp(plain_pixels[1], plain_before[1], sizeof(plain_pixels[1])) == 0;
}

/*
 * The 256 operations over colour and monochrome surfaces of three layouts,
 * between two of them or over each other on one, with any brush or none, and
 * stretched from one to the other: each pixel by its definition, whatever way
 * gfx_blt and gfx_stretch take to it (ADR-781).
 */
static void test_operations(void)
{
    plain_seed = 1;
    for (uint32_t rop = 0; rop < 256; rop++) {
        bool as_defined = true;
        bool stretched = true;
        bool uses[3] = {false, false, false};
        char what[64];
        /* A plain copy goes another way where the layouts of both surfaces allow it. */
        uint32_t rounds = rop == 0xCCU ? 20U * PLAIN_ROUNDS : PLAIN_ROUNDS;

        for (uint32_t round = 0; round < rounds; round++) {
            as_defined = blt_as_defined((uint8_t) rop) && as_defined;
        }
        for (uint32_t round = 0; round < rounds; round++) {
            stretched = stretch_as_defined((uint8_t) rop) && stretched;
        }
        for (uint32_t inputs = 0; inputs < 8; inputs++) {
            for (uint32_t which = 0; which < 3; which++) {
                uses[which] =
                    uses[which] || (rop >> inputs & 1U) != (rop >> (inputs ^ (1U << which)) & 1U);
            }
        }
        snprintf(what, sizeof(what), "operation %02X, a pixel at a time", (unsigned int) rop);
        host_expect(what, as_defined);
        snprintf(what, sizeof(what), "operation %02X stretched", (unsigned int) rop);
        host_expect(what, stretched);
        snprintf(what, sizeof(what), "operation %02X's inputs", (unsigned int) rop);
        host_expect(what, gfx_rop3_uses_destination((uint8_t) rop) == uses[0] &&
                              gfx_rop3_uses_source((uint8_t) rop) == uses[1] &&
                              gfx_rop3_uses_pattern((uint8_t) rop) == uses[2]);
    }
}

/* ---- rows of every format ---------------------------------------------------- */

/* Longer than GfxFoundColors has places. */
#define ROW_PIXELS 700U
#define ROW_FORMATS 1500U

/* A format with its table, and a row of it with the colours to store there. */
typedef struct RandomRow
{
    GfxColor table[256];
    GfxRowFormat format;
    uint8_t bytes[ROW_PIXELS * 4U];
    uint32_t first;
    uint32_t count;
    GfxColor colors[ROW_PIXELS];
} RandomRow;

/* Tables as short and as long as they may be, with colours twice in them and their top bytes set.
 */
static void random_format(RandomRow *row)
{
    static const GfxRowFormat kinds[] = {
        {1, NULL, 0, GfxFieldsNone}, {4, NULL, 0, GfxFieldsNone},  {8, NULL, 0, GfxFieldsNone},
        {8, NULL, 0, GfxFieldsNone}, {16, NULL, 0, GfxFieldsNone}, {16, NULL, 0, GfxFields555},
        {16, NULL, 0, GfxFields565}, {24, NULL, 0, GfxFieldsNone}, {32, NULL, 0, GfxFieldsNone},
        {32, NULL, 0, GfxFields888},
    };
    static const uint32_t counts[] = {0, 1, 2, 3, 16, 40, 255, 256};

    row->format = kinds[plain_random(sizeof(kinds) / sizeof(kinds[0]))];
    if (row->format.bits > 8 || plain_random(16) == 0) {
        return;
    }
    row->format.table = row->table;
    row->format.table_count = plain_random(2) == 0
                                  ? counts[plain_random(sizeof(counts) / sizeof(counts[0]))]
                                  : 1U << row->format.bits;
    for (uint32_t index = 0; index < 256; index++) {
        row->table[index] = plain_color() ^ plain_random(2) << 30;
    }
    if (plain_random(3) == 0) {
        row->table[0] = BLACK;
        row->table[1] = WHITE;
    }
}

/* Colours of the table, near them and any other, often one after the other the same. */
static void random_colors(RandomRow *row)
{
    row->first = plain_random(20);
    row->count = plain_random(4) == 0 ? ROW_PIXELS - row->first : plain_random(40);
    for (uint32_t i = 0; i < sizeof(row->bytes); i++) {
        row->bytes[i] = (uint8_t) plain_random(256);
    }
    for (uint32_t i = 0; i < row->count; i++) {
        uint32_t which = plain_random(4);

        if (which == 0 && i != 0) {
            row->colors[i] = row->colors[i - 1U];
        } else if (which == 1 && row->format.table_count != 0) {
            row->colors[i] =
                (row->table[plain_random(row->format.table_count)] ^ plain_random(4)) & 0x00FFFFFFU;
        } else {
            row->colors[i] = plain_color();
        }
    }
}

/* The table's nearest colour, the first of equals; but a black and white one has a rule of its own.
 */
static uint32_t nearest_as_said(const GfxRowFormat *format, GfxColor color)
{
    uint32_t nearest = 0;
    uint32_t least = UINT32_MAX;

    if (format->table_count == 2 && (format->table[0] & 0x00FFFFFFU) == BLACK &&
        (format->table[1] & 0x00FFFFFFU) == WHITE) {
        return gfx_mono_is_white(color) ? 1U : 0U;
    }
    for (uint32_t index = 0; index < format->table_count; index++) {
        uint32_t distance = 0;

        for (uint32_t shift = 0; shift < 24U; shift += 8U) {
            int32_t gap = (int32_t) (color >> shift & 0xFFU) -
                          (int32_t) (format->table[index] >> shift & 0xFFU);

            distance += (uint32_t) (gap * gap);
        }
        if (distance < least) {
            nearest = index;
            least = distance;
        }
    }

    return nearest;
}

/*
 * Runs of rows of random formats: read, stored and settled as gfx_row_read
 * and gfx_row_write do it a pixel at a time, nothing beside the run touched,
 * and the index of the nearest colour as it is defined.
 */
static void test_random_rows(void)
{
    static GfxFoundColors found;
    static RandomRow row;
    bool same_read = true;
    bool same_written = true;
    bool same_settled = true;
    bool nearest = true;

    plain_seed = 2;
    for (uint32_t round = 0; round < ROW_FORMATS * 3U; round++) {
        static GfxColor read[ROW_PIXELS];
        static uint8_t one_by_one[ROW_PIXELS * 4U];

        /* Three rows of a format, so that what one looked for serves the next. */
        if (round % 3U == 0) {
            random_format(&row);
            gfx_found_forget(&found);
        }
        random_colors(&row);

        gfx_row_read_run(row.bytes, row.first, row.count, &row.format, read);
        memcpy(one_by_one, row.bytes, sizeof(one_by_one));
        for (uint32_t i = 0; i < row.count; i++) {
            same_read = same_read && read[i] == gfx_row_read(row.bytes, row.first + i, &row.format);
            nearest = nearest && gfx_row_index(&row.format, row.colors[i]) ==
                                     nearest_as_said(&row.format, row.colors[i]);
            gfx_row_write(one_by_one, row.first + i, &row.format, row.colors[i]);
        }

        gfx_row_write_run(row.bytes, row.first, row.count, &row.format, row.colors, &found);
        same_written = same_written && memcmp(one_by_one, row.bytes, sizeof(one_by_one)) == 0;

        gfx_row_settle(row.colors, row.count, &row.format, &found);
        for (uint32_t i = 0; i < row.count; i++) {
            same_settled = same_settled &&
                           row.colors[i] == gfx_row_read(one_by_one, row.first + i, &row.format);
        }
    }
    host_expect("rows: read in runs as a pixel at a time", same_read);
    host_expect("rows: stored in runs as a pixel at a time", same_written);
    host_expect("rows: settled to what a row gives back", same_settled);
    host_expect("rows: a colour's index is its nearest's", nearest);
}

/*
 * What was found in one table is not taken for another's, however often it
 * was forgotten in between: also when the turns have come round to its own.
 */
static void test_found_turns(void)
{
    static const GfxColor tables[2][2] = {{GFX_RGB(255, 0, 0), GFX_RGB(0, 0, 255)},
                                          {GFX_RGB(0, 0, 255), GFX_RGB(255, 0, 0)}};
    static GfxFoundColors found;
    bool right = true;

    memset(&found, 0, sizeof(found));
    for (uint32_t turns = 1; turns < 600; turns++) {
        GfxColor color = GFX_RGB(255, 0, 0);

        for (uint32_t which = 0; which < 2; which++) {
            GfxRowFormat format = {8, tables[which], 2, GfxFieldsNone};
            uint8_t index = 9;

            for (uint32_t turn = 0; turn < turns; turn++) {
                gfx_found_forget(&found);
            }
            gfx_row_write_run(&index, 0, 1, &format, &color, &found);
            right = right && index == which;
        }
    }
    host_expect("rows: a colour found is forgotten with its table", right);
}

void test_gfx_bitmap(void)
{
    test_rle();
    test_dithered();
    test_operations();
    test_random_rows();
    test_found_turns();
    load_trace();
    host_expect("Q34BMP's trace is there", trace_count > 400);
    if (trace_count == 0) {
        return;
    }
    test_rops();
    test_mono();
    test_stretch();
    test_stretch_axes();
    test_stretch_ratios();
    test_card_back_span();
    test_patblt();
    test_getdib();
    test_dib_blits();
    test_rows();
    test_obm();
}
