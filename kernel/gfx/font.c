/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "font.h"

#include "gfx_font_spleen_6x12.inc"

static const GfxFont spleen_6x12 = {
    .width = SPLEEN_6X12_WIDTH,
    .height = SPLEEN_6X12_HEIGHT,
    .ascent = SPLEEN_6X12_ASCENT,
    .glyph_count = SPLEEN_6X12_GLYPHS,
    .rows = spleen_6x12_rows,
    .map = spleen_6x12_map,
};

const GfxFont *gfx_font_system(void)
{
    return &spleen_6x12;
}
