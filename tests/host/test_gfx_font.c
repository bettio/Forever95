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
 * they do not share, Small Fonts' '1', is named. A local assets build
 * (FOREVER95_WIN95_FONTS) converts Windows 95's own .FON files instead, and
 * every line is then held, with nothing excepted.
 */

#include "host_test.h"

#include "font.h"
#include "text.h"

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

/*
 * Each strike against the fsize line of the same face, height, internal
 * leading and average width: what EnumFontFamilies said. The two last tell
 * apart Terminal's strikes of one height.
 */
static void expect_sizes(void)
{
    uint32_t checked = 0;
    char message[96];

    for (uint32_t index = 0; index < gfx_font_count(); index++) {
        const GfxFont *font = gfx_font_at(index);
        char prefix[80];

        snprintf(prefix, sizeof(prefix), "Q35FONT|fsize|face=%s|th=%u|il=%u|ac=%u|", font->face,
                 font->height, font->internal_leading, font->average_width);

        const char *line = strstr(trace, prefix);

        if (line == NULL) {
            continue;
        }
        snprintf(message, sizeof(message), "%s %u: metrics are Windows 95's", font->face,
                 font->height);
        host_expect(message, field(line, "mc") == font->maximum_width &&
                                 field(line, "wt") == font->weight &&
                                 field(line, "cs") == font->charset);
        checked++;
    }
    /* Every strike; in the committed table, but Terminal, which Spleen stands in for. */
    host_expect_u32("strikes held to an fsize line", checked,
                    gfx_font_count() - (FOREVER95_WIN95_FONTS ? 0 : 1));
}

static void test_order(void)
{
#if FOREVER95_WIN95_FONTS
    /*
     * Windows 95's 40 raster strikes, the System font first: Q35FONT's 41
     * fsize lines but TrueType Symbol's 39 pixels.
     */
    bool same = gfx_font_count() == 40 && strcmp(gfx_font_at(0)->face, "System") == 0;
#else
    static const char *const faces[] = {"System",        "Fixedsys",      "Terminal",
                                        "MS Sans Serif", "MS Sans Serif", "MS Sans Serif",
                                        "Courier",       "Small Fonts"};
    bool same = gfx_font_count() == sizeof(faces) / sizeof(faces[0]);

    for (uint32_t index = 0; same && index < gfx_font_count(); index++) {
        same = strcmp(gfx_font_at(index)->face, faces[index]) == 0;
    }
#endif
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

/* ---- styles: the rules phase of Q35FONT, drawn with the committed glyphs ------ */

#define INK_WIDTH 64
#define INK_HEIGHT 32
#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)
#define BLACK GFX_RGB(0x00, 0x00, 0x00)

static uint32_t ink_storage[INK_WIDTH * INK_HEIGHT];
static GfxSurface ink_surface;

typedef struct RuleFont
{
    const char *name;
    const char *face;
    uint32_t height;
} RuleFont;

/* Q35FONT's q35_rule_fonts, at the strikes Windows 95 chose for them; Arial is TrueType. */
static const RuleFont rule_fonts[] = {
    {"mss8", "MS Sans Serif", 13}, {"mss10", "MS Sans Serif", 16}, {"sys", "System", 16},
    {"cour", "Courier", 13},       {"small", "Small Fonts", 11},
};

/*
 * Where Wine's glyphs are not Windows 95's: the 'g' of MS Sans Serif 8 and 10
 * and of Courier, so whatever counts its pixels.
 */
static const char *const not_shared[] = {
    "mss8 r_Hg",   "mss8 u_Hg",  "mss8 uline", "mss8 s_Hg", "mss10 r_Hg",
    "mss10 uline", "mss10 s_Hg", "cour r_Hg",  "cour u_Hg", "cour s_Hg",
};

static bool shared(const char *font, const char *line)
{
    char key[32];

    if (FOREVER95_WIN95_FONTS) {
        return true;
    }

    snprintf(key, sizeof(key), "%s %s", font, line);
    for (uint32_t index = 0; index < sizeof(not_shared) / sizeof(not_shared[0]); index++) {
        if (strcmp(not_shared[index], key) == 0) {
            return false;
        }
    }

    return true;
}

/* CRC-32 as PROBEPX's probe_crc32 and zlib compute it. */
static uint32_t crc32_add(uint32_t crc, const uint8_t *bytes, uint32_t count)
{
    crc = ~crc;
    for (uint32_t index = 0; index < count; index++) {
        crc ^= bytes[index];
        for (uint32_t bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
        }
    }

    return ~crc;
}

/* Text at 2,2 in black on white, transparent, as Q35FONT's q35_draw. */
static void ink_draw(const GfxFace *face, const char *text)
{
    for (uint32_t index = 0; index < INK_WIDTH * INK_HEIGHT; index++) {
        ink_storage[index] = WHITE;
    }
    gfx_surface_init(&ink_surface, ink_storage, INK_WIDTH, INK_HEIGHT,
                     INK_WIDTH * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gfx_draw_text(&ink_surface, NULL, 2, 2, face, text, (uint32_t) strlen(text), NULL, BLACK, NULL);
}

static bool inked(const uint32_t *pixels, int32_t x, int32_t y)
{
    return pixels[y * INK_WIDTH + x] != WHITE;
}

/* What PROBEPX's probe_px_ink prints of the pixels, or of those @p over adds to @p base. */
static void ink_line(const uint32_t *pixels, const uint32_t *base, char *out, size_t size)
{
    int32_t box[4] = {INK_WIDTH, INK_HEIGHT, 0, 0};
    uint32_t count = 0;
    uint32_t crc = 0;

    for (int32_t y = 0; y < INK_HEIGHT; y++) {
        for (int32_t x = 0; x < INK_WIDTH; x++) {
            if (!inked(pixels, x, y) || (base != NULL && inked(base, x, y))) {
                continue;
            }

            uint8_t at[8] = {(uint8_t) x, 0, 0, 0, (uint8_t) y, 0, 0, 0};

            crc = crc32_add(crc, at, sizeof(at));
            count++;
            box[0] = x < box[0] ? x : box[0];
            box[1] = y < box[1] ? y : box[1];
            box[2] = x + 1 > box[2] ? x + 1 : box[2];
            box[3] = y + 1 > box[3] ? y + 1 : box[3];
        }
    }
    if (count == 0) {
        box[0] = box[1] = box[2] = box[3] = 0;
    }
    if (base == NULL) {
        snprintf(out, size, "|box=%d,%d,%d,%d|n=%u|crc=0x%08X", box[0], box[1], box[2], box[3],
                 count, crc);
    } else {
        snprintf(out, size, "|n=%u|box=%d,%d,%d,%d", count, box[0], box[1], box[2], box[3]);
    }
}

/* The @p nth line starting with @p prefix, from the start of the trace. */
static const char *nth_line(const char *prefix, uint32_t nth)
{
    const char *line = strstr(trace, prefix);

    while (line != NULL && nth-- > 0) {
        line = strstr(line + 1, prefix);
    }

    return line;
}

static uint32_t ink_checks;

static void expect_ink(const RuleFont *font, uint32_t index, const char *what, const char *got)
{
    char prefix[48];
    char message[96];

    if (!shared(font->name, what)) {
        return;
    }
    if (strcmp(what, "uline") == 0 || strcmp(what, "strike") == 0) {
        snprintf(prefix, sizeof(prefix), "Q35FONT|%s|f=%s", what, font->name);
    } else {
        snprintf(prefix, sizeof(prefix), "Q35FONT|ink|f=%s", what);
    }

    const char *line = strcmp(what, "uline") == 0 || strcmp(what, "strike") == 0
                           ? nth_line(prefix, 0)
                           : nth_line(prefix, index);
    bool same = line != NULL && strncmp(line + strlen(prefix), got, strlen(got)) == 0;

    snprintf(message, sizeof(message), "%s %s is Windows 95's (%s)", font->name, what, got);
    host_expect(message, same);
    ink_checks++;
}

static void test_styles(void)
{
    static uint32_t regular[INK_WIDTH * INK_HEIGHT];
    char got[64];

    for (uint32_t index = 0; index < sizeof(rule_fonts) / sizeof(rule_fonts[0]); index++) {
        const RuleFont *font = &rule_fonts[index];
        GfxFace face = gfx_face_plain(strike(font->face, font->height));

        ink_draw(&face, "HI");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "r_HI", got);

        /* Weight 700 emboldens a strike of 400, not System's own 700; 900 emboldens both. */
        face.bold = face.font->weight < 700;
        ink_draw(&face, "HI");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "b_HI", got);
        face.bold = true;
        ink_draw(&face, "HI");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "x_HI", got);
        face.bold = false;

        ink_draw(&face, "lI");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "r_lI", got);
        face.italic = true;
        ink_draw(&face, "lI");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "i_lI", got);
        face.italic = false;

        ink_draw(&face, "Hg");
        memcpy(regular, ink_storage, sizeof(regular));
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "r_Hg", got);
        face.underline = true;
        ink_draw(&face, "Hg");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "u_Hg", got);
        ink_line(ink_storage, regular, got, sizeof(got));
        expect_ink(font, index, "uline", got);
        face.underline = false;
        face.strike_out = true;
        ink_draw(&face, "Hg");
        ink_line(ink_storage, NULL, got, sizeof(got));
        expect_ink(font, index, "s_Hg", got);
        ink_line(ink_storage, regular, got, sizeof(got));
        expect_ink(font, index, "strike", got);
    }
    host_expect_u32("every rule line the glyphs can show was held", ink_checks,
                    FOREVER95_WIN95_FONTS ? 50 : 40);

    /* extent0: italic "Hello" in MS Sans Serif 8 reaches 30, its advances 24 and overhang 6. */
    GfxFace italic = gfx_face_plain(strike("MS Sans Serif", 13));

    italic.italic = true;
    host_expect_u32("italic overhang (extent0)", (uint32_t) gfx_face_overhang(&italic), 6);
    host_expect_u32(
        "italic Hello",
        (uint32_t) (gfx_text_width(&italic, "Hello", 5, NULL) + gfx_face_overhang(&italic)), 30);
}

void test_gfx_font(void)
{
    host_expect("the Q35FONT trace can be read", load_trace());
    test_order();
    expect_widths("mss8", "MS Sans Serif", 13, 0);
    expect_widths("sys", "System", 16, 0);
    expect_widths("cour", "Courier", 13, 0);
    expect_widths("small", "Small Fonts", 11, FOREVER95_WIN95_FONTS ? 0 : '1');
    expect_sizes();
    test_glyphs();
    test_styles();
}
