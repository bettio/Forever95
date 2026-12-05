/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_font.h"

#include <stddef.h>

#include "libk.h"

#define SCALE_MAX 8
#define DEFAULT_CHARACTER 16
#define NORMAL_WEIGHT 400
#define BOLD_GAP 200

#define PENALTY_SMALLER 150
#define PENALTY_BIGGER 600
#define PENALTY_BIGGER_PIXEL 150
#define PENALTY_SCALED 50
#define PENALTY_SCALE_STEP 20
#define PENALTY_ASPECT 300
#define PENALTY_WIDTH 50
#define PENALTY_FACE 10000
#define PENALTY_CHARSET 65000
#define DEVICE_RESOLUTION 96

#define INTERFACE_FACE "MS Sans Serif"
#define INTERFACE_BOLD 700

static char folded(char letter)
{
    return letter >= 'a' && letter <= 'z' ? (char) (letter - 'a' + 'A') : letter;
}

static bool same_face(const char *one, const char *other)
{
    for (uint32_t index = 0; index < GUI_FONT_FACE_SIZE; index++) {
        if (folded(one[index]) != folded(other[index])) {
            return false;
        }
        if (one[index] == '\0') {
            return true;
        }
    }

    return true;
}

static int32_t weight_of(const GuiFontRequest *request)
{
    return request->weight > 0 ? request->weight : NORMAL_WEIGHT;
}

static bool emboldened(const GfxFont *font, const GuiFontRequest *request)
{
    return weight_of(request) - (int32_t) font->weight >= BOLD_GAP;
}

/*
 * WIN.INI's [FontSubstitutes] as Windows 95 installs it (the reference
 * image's): a face named on the left is mapped as the face on the right.
 * The dialogs of programs written for Windows NT ask for "MS Shell Dlg",
 * which Windows 95 draws in MS Sans Serif. One pair a line, as WIN.INI lists
 * them, which clang-format would pack into columns.
 */
/* clang-format off */
static const char *const SUBSTITUTES[][2] = {
    {"Helv", "MS Sans Serif"},
    {"Tms Rmn", "MS Serif"},
    {"Times", "Times New Roman"},
    {"Helvetica", "Arial"},
    {"MS Shell Dlg", "MS Sans Serif"},
};
/* clang-format on */

const char *gui_font_substitute(const char *face)
{
    for (uint32_t index = 0; index < sizeof(SUBSTITUTES) / sizeof(SUBSTITUTES[0]); index++) {
        if (same_face(face, SUBSTITUTES[index][0])) {
            return SUBSTITUTES[index][1];
        }
    }

    return face;
}

/*
 * STAND-IN until TrueType: Windows 95's three TrueType families, which
 * programs name and WordPad lists only for a face that is not raster, drawn
 * with the raster face nearest in kind that the table has, the first of its
 * two present, scaled by whole steps as any face is. Each is enumerated with
 * the pitch and family Windows 95 gives the family.
 */
typedef struct
{
    const char *name;
    uint8_t pitch_and_family;
    const char *faces[2];
} StandIn;

/* clang-format off: one family to a line. */
static const StandIn STAND_INS[] = {
    {"Arial", 0x22, {"MS Sans Serif", "MS Sans Serif"}},
    {"Courier New", 0x31, {"Courier", "MS Sans Serif"}},
    {"Times New Roman", 0x12, {"MS Serif", "MS Sans Serif"}},
};
/* clang-format on */

#define STAND_IN_COUNT (sizeof(STAND_INS) / sizeof(STAND_INS[0]))

uint32_t gui_font_stand_in_count(void)
{
    return STAND_IN_COUNT;
}

const char *gui_font_stand_in_name(uint32_t index)
{
    return index < STAND_IN_COUNT ? STAND_INS[index].name : NULL;
}

uint8_t gui_font_stand_in_family(uint32_t index)
{
    return index < STAND_IN_COUNT ? STAND_INS[index].pitch_and_family : 0;
}

static const GfxFont *first_of(const GfxFont *fonts, uint32_t count, const char *face)
{
    for (uint32_t index = 0; index < count; index++) {
        if (same_face(fonts[index].face, face)) {
            return &fonts[index];
        }
    }

    return NULL;
}

const GfxFont *gui_font_stand_in_strike(const GfxFont *fonts, uint32_t count, uint32_t index)
{
    const GfxFont *found = NULL;

    for (uint32_t face = 0; index < STAND_IN_COUNT && face < 2U && found == NULL; face++) {
        found = first_of(fonts, count, STAND_INS[index].faces[face]);
    }

    return found;
}

const char *gui_font_stand_in_of(const char *face)
{
    for (uint32_t index = 0; index < STAND_IN_COUNT; index++) {
        if (same_face(face, STAND_INS[index].name)) {
            return STAND_INS[index].name;
        }
    }

    return NULL;
}

/* The face the mapper looks for: a substitute's, and a stand-in's face for its family. */
static const char *wanted_face(const GfxFont *fonts, uint32_t count, const char *requested)
{
    const char *face = gui_font_substitute(requested);

    for (uint32_t index = 0; index < STAND_IN_COUNT; index++) {
        const GfxFont *strike = same_face(face, STAND_INS[index].name)
                                    ? gui_font_stand_in_strike(fonts, count, index)
                                    : NULL;

        if (strike != NULL) {
            return strike->face;
        }
    }

    return face;
}

static uint32_t penalty(const GfxFont *font, int32_t scale, const GuiFontRequest *request,
                        const char *wanted, bool *allowed)
{
    int32_t character = (int32_t) font->height - (int32_t) font->internal_leading;
    int32_t target = request->height > 0   ? request->height
                     : request->height < 0 ? -request->height
                                           : DEFAULT_CHARACTER;
    int32_t unit = request->height > 0 ? (int32_t) font->height : character;
    int32_t value = unit * scale;
    uint32_t total = 0;

    *allowed = scale == 1 || unit * 3 >= target;
    if (value <= target) {
        total += (uint32_t) (target - value) * PENALTY_SMALLER;
    } else {
        total += PENALTY_BIGGER + (uint32_t) (value - target) * PENALTY_BIGGER_PIXEL;
    }
    if (scale > 1) {
        total += PENALTY_SCALED + (uint32_t) (scale - 1) * PENALTY_SCALE_STEP;
    }
    if (font->vertical_resolution != DEVICE_RESOLUTION ||
        font->horizontal_resolution != DEVICE_RESOLUTION) {
        total += PENALTY_ASPECT;
    }

    int32_t apart = weight_of(request) - (int32_t) font->weight;

    total += (uint32_t) (apart < 0 ? -apart : apart) / 10U;
    if (request->width > 0) {
        int32_t wide = (int32_t) font->average_width * scale - request->width;

        total += (uint32_t) (wide < 0 ? -wide : wide) * PENALTY_WIDTH;
    }

    bool named = same_face(font->face, wanted);

    if (!named) {
        total += PENALTY_FACE;
    }
    if (request->charset == GUI_FONT_ANSI_CHARSET || request->charset == GUI_FONT_DEFAULT_CHARSET
            ? !named && font->charset != GUI_FONT_ANSI_CHARSET
            : font->charset != request->charset) {
        total += PENALTY_CHARSET;
    }

    return total;
}

GfxFace gui_font_choose(const GfxFont *fonts, uint32_t count, const GuiFontRequest *request)
{
    const GfxFont *best = NULL;
    uint32_t best_penalty = 0;
    int32_t best_scale = 1;
    const char *wanted = wanted_face(fonts, count, request->face);

    for (uint32_t index = 0; index < count; index++) {
        for (int32_t scale = 1; scale <= SCALE_MAX; scale++) {
            bool allowed;
            uint32_t cost = penalty(&fonts[index], scale, request, wanted, &allowed);

            /* Strictly lower: on a tie the less scaled, then the first loaded, stays. */
            if (allowed && (best == NULL || cost < best_penalty ||
                            (cost == best_penalty && scale < best_scale))) {
                best = &fonts[index];
                best_penalty = cost;
                best_scale = scale;
            }
        }
    }

    GfxFace face = gfx_face_plain(best != NULL ? best : &fonts[0]);

    face.scale = (uint8_t) best_scale;
    face.bold = emboldened(face.font, request);
    face.italic = request->italic;
    face.underline = request->underline;
    face.strike_out = request->strike_out;

    return face;
}

void gui_font_metrics(const GfxFace *face, const GuiFontRequest *request, GuiFontMetrics *out)
{
    const GfxFont *font = face->font;
    int32_t scale = face->scale;
    int32_t bold = face->bold ? 1 : 0;

    out->height = (int32_t) font->height * scale;
    out->ascent = (int32_t) font->ascent * scale;
    out->descent = out->height - out->ascent;
    out->internal_leading = (int32_t) font->internal_leading * scale;
    out->external_leading = (int32_t) font->external_leading * scale;
    out->average_width = gfx_face_average(face);
    out->maximum_width = (int32_t) font->maximum_width * scale + bold;
    out->weight = face->bold ? weight_of(request) : (int32_t) font->weight;
    out->overhang = gfx_face_overhang(face);
    out->digitized_aspect_x = font->horizontal_resolution;
    out->digitized_aspect_y = font->vertical_resolution;
    out->first_char = font->first_char;
    out->last_char = font->last_char;
    out->default_char = font->default_char;
    out->break_char = font->break_char;
    out->italic = face->italic ? 1 : 0;
    out->underlined = face->underline ? 1 : 0;
    out->struck_out = face->strike_out ? 1 : 0;
    out->pitch_and_family = font->pitch_and_family;
    out->charset = font->charset;
}

int32_t gui_font_char_width(const GfxFace *face, uint8_t byte)
{
    return gfx_face_advance(face, byte) + gfx_face_overhang(face);
}

int32_t gui_font_base_width(const GfxFace *face)
{
    static const char letters[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";
    int32_t extent =
        gfx_text_width(face, letters, sizeof(letters) - 1U, NULL) + gfx_face_overhang(face);

    return (extent / 26 + 1) / 2;
}

void gui_font_interface(gui_font_interface_t which, GuiFontRequest *out)
{
    static const int8_t heights[] = {
        [GuiFontCaption] = -11, [GuiFontSmallCaption] = -5, [GuiFontMenu] = -11,
        [GuiFontStatus] = -11,  [GuiFontMessage] = -11,     [GuiFontIconTitle] = -8,
    };

    memset(out, 0, sizeof(*out));
    out->height = heights[which];
    out->weight = which == GuiFontCaption ? INTERFACE_BOLD : NORMAL_WEIGHT;
    memcpy(out->face, INTERFACE_FACE, sizeof(INTERFACE_FACE));
}

GfxFace gui_font_interface_face(gui_font_interface_t which)
{
    GuiFontRequest request;

    gui_font_interface(which, &request);

    return gui_font_choose(gfx_font_at(0), gfx_font_count(), &request);
}
