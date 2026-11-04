/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The strikes the build converted, held to what Windows 95 said of its own
 * faces of the same names and sizes in Q35FONT's trace, read here at run
 * time: GetCharWidthA of 32..126 ("widths") and each size's metrics
 * ("fsize"). Wine's fonts are drawn to Windows 95's metrics; the one width
 * they do not share, Small Fonts' '1', is named.
 */

#include "host_test.h"

#include "font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q35FONT.TXT"

static char trace[65536];

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(trace, 1, sizeof(trace) - 1, file);

    trace[size] = '\0';
    fclose(file);

    return size > 0 && size < sizeof(trace) - 1;
}

static const GfxFont *strike(const char *face, uint32_t height)
{
    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);

        if (strcmp(font->face, face) == 0 && font->height == height) {
            return font;
        }
    }

    return NULL;
}

/* The value of field @p name on the line starting at @p line, or -1. */
static long field(const char *line, const char *name)
{
    char key[24];
    const char *end = strchr(line, '\n');

    snprintf(key, sizeof(key), "|%s=", name);

    const char *at = strstr(line, key);

    if (at == NULL || (end != NULL && at > end)) {
        return -1;
    }

    return strtol(at + strlen(key), NULL, 0);
}

/* The digits of field @p key on the line at @p line, appended to @p digits. */
static void append_digits(const char *line, const char *key, char *digits, uint32_t *count)
{
    const char *at = strstr(line, key);

    if (at == NULL) {
        return;
    }
    for (at += strlen(key); *at != '|' && *at != '\r' && *at != '\n' && *at != '\0' && *count < 95;
         at++) {
        digits[(*count)++] = *at;
    }
}

/* Each GetCharWidthA of 32..126 as one base-36 digit, from both "widths" lines of @p name. */
static bool trace_widths(const char *name, char digits[96])
{
    char prefix[48];
    uint32_t count = 0;

    snprintf(prefix, sizeof(prefix), "Q35FONT|widths|f=%s|ok=1|from=", name);
    for (const char *line = strstr(trace, prefix); line != NULL; line = strstr(line + 1, prefix)) {
        append_digits(line, "|r0=", digits, &count);
        append_digits(line, "|r1=", digits, &count);
    }
    digits[count] = '\0';

    return count == 95;
}

static void expect_widths(const char *name, const char *face, uint32_t height, char differ)
{
    const GfxFont *font = strike(face, height);
    char digits[96];
    char message[96];
    uint32_t wrong = 0;

    host_expect("a widths line for the face", trace_widths(name, digits));
    host_expect("the strike is in the table", font != NULL);
    if (font == NULL) {
        return;
    }
    for (uint32_t byte = 32; byte <= 126; byte++) {
        char digit = digits[byte - 32];
        uint32_t windows = (uint32_t) (digit <= '9' ? digit - '0' : digit - 'a' + 10);

        if (gfx_font_width(font, (uint8_t) byte) != windows && (char) byte != differ) {
            wrong++;
        }
    }
    snprintf(message, sizeof(message), "%s %u: every width of 32..126 is Windows 95's", face,
             height);
    host_expect_u32(message, wrong, 0);
}

/* Each strike against the fsize line of the same face and height: what EnumFontFamilies said. */
static void expect_sizes(void)
{
    uint32_t checked = 0;
    char message[96];

    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);
        char prefix[64];

        if (strcmp(font->face, "Terminal") == 0) {
            continue;
        }
        snprintf(prefix, sizeof(prefix), "Q35FONT|fsize|face=%s|th=%u|", font->face, font->height);

        const char *line = strstr(trace, prefix);

        if (line == NULL) {
            continue;
        }
        snprintf(message, sizeof(message), "%s %u: metrics are Windows 95's", font->face,
                 font->height);
        host_expect(message, field(line, "il") == font->internal_leading &&
                                 field(line, "ac") == font->average_width &&
                                 field(line, "mc") == font->maximum_width &&
                                 field(line, "wt") == font->weight &&
                                 field(line, "cs") == font->charset);
        checked++;
    }
    /* Every strike but Terminal, which Spleen stands in for at its own size. */
    host_expect_u32("strikes held to an fsize line", checked, gfx_font_count() - 1);
}

static void test_order(void)
{
    static const char *const faces[] = {"System",        "Fixedsys",      "Terminal",
                                        "MS Sans Serif", "MS Sans Serif", "MS Sans Serif",
                                        "Courier",       "Small Fonts"};
    bool same = gfx_font_count() == sizeof(faces) / sizeof(faces[0]);

    for (uint32_t index = 0; same && index < gfx_font_count(); index++) {
        same = strcmp(gfx_font_at(index)->face, faces[index]) == 0;
    }
    host_expect("the strikes in the order Windows 95 loads its fonts", same);
    host_expect("nothing past the last", gfx_font_at(gfx_font_count()) == NULL);
    host_expect_u32("Terminal is OEM", strike("Terminal", 12)->charset, 255);
    host_expect("the window system's face is none of them",
                strcmp(gfx_font_system()->face, "Spleen") == 0);
}

static void test_glyphs(void)
{
    const GfxFont *sans = strike("MS Sans Serif", 13);

    /* Windows 95's 'I' in MS Sans Serif 8: one column, rows 2..10 (Q35FONT r_HI). */
    const uint8_t *rows = gfx_font_rows(sans, 'I');
    bool stem = gfx_font_width(sans, 'I') == 3;

    for (uint32_t row = 0; row < sans->height; row++) {
        stem = stem && rows[row] == (row >= 2 && row <= 10 ? 0x40 : 0x00);
    }
    host_expect("MS Sans Serif 8's I", stem);
    host_expect("a byte below the first is the default character's",
                gfx_font_rows(sans, 0x01) == gfx_font_rows(sans, 0x80));
}

void test_gfx_font(void)
{
    host_expect("the Q35FONT trace can be read", load_trace());
    test_order();
    expect_widths("mss8", "MS Sans Serif", 13, 0);
    expect_widths("sys", "System", 16, 0);
    expect_widths("cour", "Courier", 13, 0);
    expect_widths("small", "Small Fonts", 11, '1');
    expect_sizes();
    test_glyphs();
}
