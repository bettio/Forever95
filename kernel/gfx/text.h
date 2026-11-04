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

#include <stdint.h>

#include "draw.h"
#include "font.h"

/**
 * @brief Draw a line of text
 *
 * Each byte's glyph is placed at the right of the one before, from (x, y),
 * the top left of the first, with no kerning and no line breaks. Everything
 * is clipped as a fill is.
 *
 * @param bytes The text; a NUL is a byte like any other
 * @param background The colour of each glyph's unset pixels, or NULL to
 *                   leave them as they are
 */
void gfx_draw_text(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                   const GfxFont *font, const char *bytes, uint32_t length, GfxColor foreground,
                   const GfxColor *background);

/**
 * @brief The rectangle gfx_draw_text would cover, before clipping
 */
GfxRect gfx_text_extent(const GfxFont *font, int32_t x, int32_t y, const char *bytes,
                        uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* _TEXT_H_ */
