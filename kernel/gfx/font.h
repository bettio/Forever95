/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FONT_H_
#define _FONT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * Bitmap fonts, one GfxFont per strike: a face at one pixel size, as a font
 * resource of a Windows .FON holds it. They are converted at build time
 * (tools/font_table.py, ADR-144); nothing parses a font file at run time.
 *
 * Text is bytes, each drawn with the glyph of the byte itself between
 * first_char and last_char, or with default_char's. A glyph's rows are
 * (width + 7) / 8 bytes each, most significant bit leftmost, one row per
 * pixel of height.
 */

typedef struct GfxFont
{
    const char *face;
    /*
     * What a .FON's header says of the strike, which GetTextMetricsA answers:
     * pitch_and_family has its low bit set for a variable pitch and the
     * family above; the resolutions are the ones it was drawn for.
     */
    uint16_t points;
    uint16_t weight;
    uint16_t vertical_resolution;
    uint16_t horizontal_resolution;
    uint8_t charset;
    uint8_t pitch_and_family;
    uint8_t height;
    /* Rows from the top of the cell to the baseline. */
    uint8_t ascent;
    uint8_t internal_leading;
    uint8_t external_leading;
    uint8_t average_width;
    uint8_t maximum_width;
    uint8_t first_char;
    uint8_t last_char;
    uint8_t default_char;
    uint8_t break_char;
    /*
     * One entry a byte from first_char to last_char: its glyph's width, and
     * where its rows start in bits. All three are NULL for a strike known
     * only by its metrics (the host tests' Windows 95 faces).
     */
    const uint8_t *widths;
    const uint32_t *offsets;
    const uint8_t *bits;
} GfxFont;

/**
 * @brief How many strikes GDI chooses from
 */
uint32_t gfx_font_count(void);

/**
 * @brief Strike @p index, in the order Windows 95 loads its fonts, or NULL past the last
 */
const GfxFont *gfx_font_at(uint32_t index);

/**
 * @brief The window system's own face: Spleen 6x12
 */
const GfxFont *gfx_font_system(void);

/**
 * @brief The byte whose glyph @p byte is drawn with
 */
static inline uint8_t gfx_font_char(const GfxFont *font, uint8_t byte)
{
    return byte < font->first_char || byte > font->last_char ? font->default_char : byte;
}

/**
 * @brief How wide the glyph @p byte is drawn with is
 */
static inline uint32_t gfx_font_width(const GfxFont *font, uint8_t byte)
{
    return font->widths[gfx_font_char(font, byte) - font->first_char];
}

/**
 * @brief The rows of the glyph @p byte is drawn with, (width + 7) / 8 bytes each
 */
static inline const uint8_t *gfx_font_rows(const GfxFont *font, uint8_t byte)
{
    return font->bits + font->offsets[gfx_font_char(font, byte) - font->first_char];
}

#ifdef __cplusplus
}
#endif

#endif /* _FONT_H_ */
