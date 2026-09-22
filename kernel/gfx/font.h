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
 * A fixed-cell bitmap font, converted from BDF at build time
 * (tools/bdf_to_f95font.py); nothing parses a font file at run time. Each
 * glyph is one byte per row, most significant bit leftmost, so a cell is at
 * most 8 pixels wide. Text is Windows code page 1252 bytes, and every byte
 * has a glyph: one the font lacks, control codes included, is drawn as '?'.
 *
 * Layout code reads the metrics from here, so a different face changes no
 * other file.
 */

typedef struct
{
    uint8_t width;
    uint8_t height;
    /* Rows from the top of the cell to the baseline. */
    uint8_t ascent;
    uint16_t glyph_count;
    const uint8_t *rows;
    /* A code page 1252 byte's glyph. */
    const uint8_t *map;
} GfxFont;

/**
 * @brief The one face there is: Spleen 6x12
 */
const GfxFont *gfx_font_system(void);

/**
 * @brief The rows of the glyph a code page 1252 byte is drawn with
 */
static inline const uint8_t *gfx_font_glyph(const GfxFont *font, uint8_t byte)
{
    return font->rows + (uint32_t) font->map[byte] * font->height;
}

#ifdef __cplusplus
}
#endif

#endif /* _FONT_H_ */
