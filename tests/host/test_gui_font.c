/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The font mapper held to Windows 95's own choices: Q35FONT's matrix, read
 * here at run time, with Windows 95's own raster faces described by the
 * same trace's "fsize" lines (metrics only; no glyph of theirs is here).
 * Two things the trace does not say are written in: DOSAPP.FON's 8x8 and
 * 12x8 Terminal strikes were drawn for 80x48 and 96x72 dpi (their .FON
 * headers), and MS Serif's 10- and 11-pixel strikes are SMALLE.FON's, which
 * Windows 95 loads after the Small Fonts strikes before them, so they come
 * last. A request Windows 95 answered with a TrueType face is outside the
 * mapper and skipped; every other one must come out as Windows 95's.
 */

#include "host_test.h"

#include "gui_font.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q35FONT.TXT"

#define FONTS_MAX 64

static char trace[65536];
static GfxFont fonts[FONTS_MAX];
static char names[FONTS_MAX][GUI_FONT_FACE_SIZE];
static uint32_t font_count;

static const char *const requested_faces[] = {
    "System",   "Fixedsys", "Terminal",        "MS Sans Serif", "Small Fonts",       "Courier",
    "MS Serif", "Arial",    "Times New Roman", "Courier New",   "W95T No Such Face", "",
};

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

/* The value of field @p name on the line at @p line, or -1. */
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

/* The text of field @p name, up to the next '|' or the line's end. */
static void text_field(const char *line, const char *name, char *out, size_t size)
{
    char key[24];
    const char *end = strchr(line, '\n');
    size_t used = 0;

    snprintf(key, sizeof(key), "|%s=", name);

    const char *at = strstr(line, key);

    out[0] = '\0';
    if (at == NULL || (end != NULL && at > end)) {
        return;
    }
    for (at += strlen(key);
         *at != '|' && *at != '\r' && *at != '\n' && *at != '\0' && used + 1 < size; at++) {
        out[used++] = *at;
    }
    out[used] = '\0';
}

/* The FNT pitch and family byte of a raster face, from its LOGFONT's on a "fam" line. */
static uint8_t pitch_of(const char *face)
{
    char prefix[64];

    snprintf(prefix, sizeof(prefix), "Q35FONT|fam|face=%s|type=1|", face);

    const char *line = strstr(trace, prefix);
    long logical = line != NULL ? field(line, "pf") : 0;

    return (uint8_t) ((logical & 0xF0) | ((logical & 0x0F) == 2 ? 1 : 0));
}

static void add_font(const char *line)
{
    GfxFont *font = &fonts[font_count];

    text_field(line, "face", names[font_count], sizeof(names[font_count]));
    font->face = names[font_count];
    font->height = (uint8_t) field(line, "th");
    font->internal_leading = (uint8_t) field(line, "il");
    font->ascent = (uint8_t) (font->height - font->internal_leading);
    font->average_width = (uint8_t) field(line, "ac");
    font->maximum_width = (uint8_t) field(line, "mc");
    font->weight = (uint16_t) field(line, "wt");
    font->charset = (uint8_t) field(line, "cs");
    font->pitch_and_family = pitch_of(font->face);
    font->vertical_resolution = 96;
    font->horizontal_resolution = 96;
    font_count++;
}

/* Windows 95's raster faces in the order it loads them, from the fsize lines. */
static void build_faces(void)
{
    const char *prefix = "Q35FONT|fsize|";
    uint32_t terminal = 0;

    for (const char *line = strstr(trace, prefix); line != NULL && font_count < FONTS_MAX;
         line = strstr(line + 1, prefix)) {
        char face[GUI_FONT_FACE_SIZE];

        text_field(line, "face", face, sizeof(face));
        if (strcmp(face, "MS Serif") == 0 && field(line, "th") <= 11) {
            continue;
        }
        add_font(line);
        if (strcmp(face, "Terminal") == 0) {
            terminal++;
            if (terminal == 8) {
                fonts[font_count - 1].vertical_resolution = 48;
                fonts[font_count - 1].horizontal_resolution = 80;
            } else if (terminal == 9) {
                fonts[font_count - 1].vertical_resolution = 72;
            }
        }
    }
    for (const char *line = strstr(trace, "Q35FONT|fsize|face=MS Serif|");
         line != NULL && font_count < FONTS_MAX;
         line = strstr(line + 1, "Q35FONT|fsize|face=MS Serif|")) {
        if (field(line, "th") <= 11) {
            add_font(line);
        }
    }
}

static bool raster_face(const char *face)
{
    for (uint32_t index = 0; index < font_count; index++) {
        if (strcmp(fonts[index].face, face) == 0) {
            return true;
        }
    }

    return false;
}

static void test_matrix(void)
{
    const char *prefix = "Q35FONT|tm|f=";
    uint32_t checked = 0;
    uint32_t wrong = 0;

    for (const char *line = strstr(trace, prefix); line != NULL; line = strstr(line + 1, prefix)) {
        int face_index;
        int height;
        int weight;
        char ext_prefix[48];
        char chosen[GUI_FONT_FACE_SIZE];

        if (sscanf(line + strlen(prefix), "%d,%d,%d", &face_index, &height, &weight) != 3) {
            continue;
        }
        snprintf(ext_prefix, sizeof(ext_prefix), "Q35FONT|ext|f=%d,%d,%d|", face_index, height,
                 weight);

        const char *ext = strstr(trace, ext_prefix);

        if (ext == NULL) {
            continue;
        }
        text_field(ext, "face", chosen, sizeof(chosen));
        if (!raster_face(chosen)) {
            continue;
        }

        GuiFontRequest request;

        memset(&request, 0, sizeof(request));
        request.height = height;
        request.weight = weight;
        request.charset = GUI_FONT_DEFAULT_CHARSET;
        snprintf(request.face, sizeof(request.face), "%s", requested_faces[face_index]);

        GfxFace face = gui_font_choose(fonts, font_count, &request);
        GuiFontMetrics metrics;

        gui_font_metrics(&face, &request, &metrics);
        bool same = strcmp(face.font->face, chosen) == 0 && field(line, "th") == metrics.height &&
                    field(line, "il") == metrics.internal_leading &&
                    field(line, "el") == metrics.external_leading &&
                    field(line, "ac") == metrics.average_width &&
                    field(line, "mc") == metrics.maximum_width &&
                    field(line, "tw") == metrics.weight && field(line, "ov") == metrics.overhang &&
                    field(line, "pf") == metrics.pitch_and_family &&
                    field(line, "cs") == metrics.charset;

        if (!same) {
            if (wrong < 8) {
                printf("  %s,%d,%d: chose %s %u x%u\n", requested_faces[face_index], height, weight,
                       face.font->face, face.font->height, face.scale);
            }
            wrong++;
        }
        checked++;
    }
    host_expect_u32("matrix requests that land on a raster face", checked, 178);
    host_expect_u32("of them chosen otherwise than Windows 95 did", wrong, 0);
}

/*
 * WIN.INI's [FontSubstitutes] on the reference machine: a dialog template's
 * "8, MS Shell Dlg" (Windows NT 4.0's games) lands on MS Sans Serif 8, and
 * a request for the substituted face itself is the same request.
 */
static void test_substitutes(void)
{
    GuiFontRequest request;

    host_expect("MS Shell Dlg is MS Sans Serif",
                strcmp(gui_font_substitute("MS Shell Dlg"), "MS Sans Serif") == 0);
    host_expect("the substitutes ignore case",
                strcmp(gui_font_substitute("ms shell dlg"), "MS Sans Serif") == 0);
    host_expect("Helv is MS Sans Serif", strcmp(gui_font_substitute("Helv"), "MS Sans Serif") == 0);
    host_expect("Tms Rmn is MS Serif", strcmp(gui_font_substitute("Tms Rmn"), "MS Serif") == 0);
    host_expect("Helvetica is Arial", strcmp(gui_font_substitute("Helvetica"), "Arial") == 0);
    host_expect("Times is Times New Roman",
                strcmp(gui_font_substitute("Times"), "Times New Roman") == 0);
    host_expect("a face with no substitute stays",
                strcmp(gui_font_substitute("MS Shell"), "MS Shell") == 0);

    memset(&request, 0, sizeof(request));
    request.height = -11;
    request.weight = 400;
    snprintf(request.face, sizeof(request.face), "%s", "MS Shell Dlg");

    GfxFace face = gui_font_choose(fonts, font_count, &request);

    host_expect("MS Shell Dlg 8 is drawn in MS Sans Serif",
                strcmp(face.font->face, "MS Sans Serif") == 0 && face.font->height == 13 &&
                    face.scale == 1);
}

static const char *chosen_face(const GfxFont *table, uint32_t count, const char *asked)
{
    GuiFontRequest request;

    memset(&request, 0, sizeof(request));
    request.height = -13;
    request.weight = 400;
    snprintf(request.face, sizeof(request.face), "%s", asked);

    return gui_font_choose(table, count, &request).font->face;
}

/*
 * Windows 95's TrueType families stand in as the raster faces nearest in
 * kind (STAND-IN until TrueType): Arial as MS Sans Serif, Courier New as
 * Courier, Times New Roman as MS Serif, or MS Sans Serif where a table has
 * no MS Serif, as the committed one has not; the substitutes lead to them.
 */
static void test_stand_ins(void)
{
    static GfxFont without_serif[FONTS_MAX];
    uint32_t kept = 0;

    host_expect_u32("three families", gui_font_stand_in_count(), 3);
    host_expect("Arial is MS Sans Serif",
                strcmp(chosen_face(fonts, font_count, "Arial"), "MS Sans Serif") == 0);
    host_expect("Courier New is Courier, in any case",
                strcmp(chosen_face(fonts, font_count, "courier new"), "Courier") == 0);
    host_expect("Times New Roman is MS Serif",
                strcmp(chosen_face(fonts, font_count, "Times New Roman"), "MS Serif") == 0);
    host_expect("Times leads there",
                strcmp(chosen_face(fonts, font_count, "Times"), "MS Serif") == 0);
    host_expect("Helvetica leads to Arial's",
                strcmp(chosen_face(fonts, font_count, "Helvetica"), "MS Sans Serif") == 0);
    host_expect("a stand-in's own spelling",
                strcmp(gui_font_stand_in_of("TIMES NEW ROMAN"), "Times New Roman") == 0 &&
                    gui_font_stand_in_of("MS Serif") == NULL);
    host_expect("each described by its face's first strike",
                strcmp(gui_font_stand_in_strike(fonts, font_count, 1)->face, "Courier") == 0 &&
                    gui_font_stand_in_strike(fonts, font_count, 3) == NULL &&
                    gui_font_stand_in_family(2) == 0x12);

    for (uint32_t index = 0; index < font_count; index++) {
        if (strcmp(fonts[index].face, "MS Serif") != 0) {
            without_serif[kept++] = fonts[index];
        }
    }
    host_expect(
        "with no MS Serif, Times New Roman is MS Sans Serif",
        strcmp(chosen_face(without_serif, kept, "Times New Roman"), "MS Sans Serif") == 0 &&
            strcmp(gui_font_stand_in_strike(without_serif, kept, 2)->face, "MS Sans Serif") == 0);
}

void test_gui_font(void)
{
    host_expect("the Q35FONT trace can be read", load_trace());
    build_faces();
    host_expect_u32("Windows 95's raster strikes", font_count, 41);
    test_matrix();
    test_substitutes();
    test_stand_ins();
}
