/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _TEXT_H_
#define _TEXT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"
#include "font.h"

/*
 * A font as text is drawn with it (ADR-145): a strike, scaled by a whole
 * number both ways, and what Windows 95's GDI makes of it besides, all
 * measured by Q35FONT with its own glyphs:
 * - bold: each glyph OR-ed with itself one pixel to the right, every advance
 *   one wider, and one pixel of overhang (rules b_HI, x_HI);
 * - italic: cell row r shifted right by (ascent - r) / 2 + 1, rounding down,
 *   the top row's shift being the overhang (rules i_lI, extent0; the rows
 *   below the baseline are PROVISIONAL);
 * - underline: the second row below the baseline (ascent + 1), across every
 *   advance (rules u_Hg, uline);
 * - strike-out: (ascent - internal leading) / 3 rows above the baseline,
 *   rounding up, across every advance (rules s_Hg, strike).
 */
typedef struct GfxFace
{
    const GfxFont *font;
    uint8_t scale;
    bool bold;
    bool italic;
    bool underline;
    bool strike_out;
} GfxFace;

/**
 * @brief A strike drawn as it is
 */
GfxFace gfx_face_plain(const GfxFont *font);

int32_t gfx_face_height(const GfxFace *face);
int32_t gfx_face_ascent(const GfxFace *face);

/**
 * @brief How far past the last advance the text's pixels reach
 */
int32_t gfx_face_overhang(const GfxFace *face);

/**
 * @brief How far the pen moves for one byte
 */
int32_t gfx_face_advance(const GfxFace *face, uint8_t byte);

/**
 * @brief The strike's average character width as drawn: what GetTextMetricsA
 *        answers as tmAveCharWidth
 */
int32_t gfx_face_average(const GfxFace *face);

/**
 * @brief Where the pen ends up after @p length bytes, from 0
 *
 * @param dx Each byte's own advance instead of the font's (ExtTextOutA's
 *           lpDx), or NULL
 */
int32_t gfx_text_width(const GfxFace *face, const char *bytes, uint32_t length, const int32_t *dx);

/**
 * @brief The rectangle gfx_draw_text covers, before clipping: every advance and the overhang
 */
GfxRect gfx_text_extent(const GfxFace *face, int32_t x, int32_t y, const char *bytes,
                        uint32_t length, const int32_t *dx);

/**
 * @brief Draw a line of text
 *
 * Each byte's glyph is placed at the pen, from (x, y), the top left of the
 * first cell, and the pen moves on by the byte's advance (or its dx), with
 * no kerning and no line breaks. Everything is clipped as a fill is.
 *
 * @param bytes The text; a NUL is a byte like any other
 * @param background The colour of the whole extent behind the glyphs, or
 *                   NULL to leave it as it is
 */
void gfx_draw_text(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                   const GfxFace *face, const char *bytes, uint32_t length, const int32_t *dx,
                   GfxColor foreground, const GfxColor *background);

#ifdef __cplusplus
}
#endif

#endif /* _TEXT_H_ */
