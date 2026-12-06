/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_FONT_H_
#define _GUI_FONT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "font.h"
#include "text.h"

/*
 * The font a LOGFONTA asks for, chosen as Windows 95's raster font mapper
 * chooses (ADR-145). Every strike, at every whole scale it may take, gets a
 * penalty, and the lowest wins; on a tie the less scaled, then the one loaded
 * first. Fitted on Q35FONT's matrix: all 178 requests that landed on a raster
 * face there are chosen as Windows 95 chose them, metrics and extents
 * included, with Windows 95's own faces (host.gui_font). The weights are Ron
 * Gery's for Windows 3.1's mapper where the trace does not decide them.
 *
 * - height: lfHeight > 0 asks for the cell, < 0 for the character (cell less
 *   internal leading), 0 for a character of 16 (12 points). A face smaller
 *   than asked costs 150 a pixel, a bigger one 600 and 150 a pixel;
 * - scaling: 50, and 20 a step of scale; never when the strike is
 *   under a third of the height asked (the trace's Small Fonts at -13);
 * - weight: 1 for every 10 units apart; bold is made when 200 or more are
 *   missing, and then GetTextMetricsA reports the weight asked;
 * - a strike drawn for another resolution than 96x96 dpi: 300;
 * - another face than the one named (after WIN.INI's substitutes,
 *   gui_font_substitute): 10000; another character set than ANSI
 *   in a face that was not named: 65000;
 * - lfWidth, when given: 50 a pixel of average width (PROVISIONAL: no trace
 *   asks for a width).
 */

#define GUI_FONT_FACE_SIZE 32U
#define GUI_FONT_ANSI_CHARSET 0U
#define GUI_FONT_DEFAULT_CHARSET 1U

typedef struct GuiFontRequest
{
    int32_t height;
    int32_t width;
    int32_t weight;
    bool italic;
    bool underline;
    bool strike_out;
    uint8_t charset;
    uint8_t pitch_and_family;
    char face[GUI_FONT_FACE_SIZE];
} GuiFontRequest;

/* A TEXTMETRICA's values. */
typedef struct GuiFontMetrics
{
    int32_t height;
    int32_t ascent;
    int32_t descent;
    int32_t internal_leading;
    int32_t external_leading;
    int32_t average_width;
    int32_t maximum_width;
    int32_t weight;
    int32_t overhang;
    int32_t digitized_aspect_x;
    int32_t digitized_aspect_y;
    uint8_t first_char;
    uint8_t last_char;
    uint8_t default_char;
    uint8_t break_char;
    uint8_t italic;
    uint8_t underlined;
    uint8_t struck_out;
    uint8_t pitch_and_family;
    uint8_t charset;
} GuiFontMetrics;

/* The face Windows 95 maps a named face to, or the face itself. */
const char *gui_font_substitute(const char *face);

/**
 * @brief The face a request is drawn with, from @p count strikes in load order
 */
GfxFace gui_font_choose(const GfxFont *fonts, uint32_t count, const GuiFontRequest *request);

/*
 * The stand-ins for Windows 95's TrueType families (STAND-IN until
 * TrueType): how many, each one's name and the pitch and family it is
 * enumerated with, the strike it is described by, and the stand-in a
 * requested face names (its own spelling), or NULL.
 */
uint32_t gui_font_stand_in_count(void);
const char *gui_font_stand_in_name(uint32_t index);
uint8_t gui_font_stand_in_family(uint32_t index);
const GfxFont *gui_font_stand_in_strike(const GfxFont *fonts, uint32_t count, uint32_t index);
const char *gui_font_stand_in_of(const char *face);

/**
 * @brief GetTextMetricsA's answer for a face chosen for @p request
 */
void gui_font_metrics(const GfxFace *face, const GuiFontRequest *request, GuiFontMetrics *out);

/**
 * @brief GetCharWidthA's answer: the advance and the overhang
 */
int32_t gui_font_char_width(const GfxFace *face, uint8_t byte);

/**
 * @brief The width dialogs and DrawTextA's tabs count in: the extent of the
 *        52 letters A..Z a..z over 26, plus one, halved (Q35FONT base: 8
 *        for the System font, dlg 6 for MS Sans Serif 8; Q30DRAW: a tab is
 *        64 pixels, 8 of them)
 */
int32_t gui_font_base_width(const GfxFace *face);

/*
 * The window system's own fonts, as SystemParametersInfoA describes them
 * (Q35FONT ncf): MS Sans Serif, 8 points but for the small captions and
 * the icon titles, and bold only in captions.
 */
typedef enum gui_font_interface_t
{
    GuiFontCaption,
    GuiFontSmallCaption,
    GuiFontMenu,
    GuiFontStatus,
    GuiFontMessage,
    GuiFontIconTitle,
} gui_font_interface_t;

/**
 * @brief The request one of the window system's fonts makes
 */
void gui_font_interface(gui_font_interface_t which, GuiFontRequest *out);

/**
 * @brief The face one of the window system's fonts is drawn in, chosen from
 *        the strikes the kernel carries
 */
GfxFace gui_font_interface_face(gui_font_interface_t which);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_FONT_H_ */
