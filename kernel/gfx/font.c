/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "font.h"

#include <stddef.h>

#include "gfx_fonts.inc"

uint32_t gfx_font_count(void)
{
    return GFX_FONT_COUNT;
}

const GfxFont *gfx_font_at(uint32_t index)
{
    return index < GFX_FONT_COUNT ? &gfx_fonts[index] : NULL;
}

const GfxFont *gfx_font_system(void)
{
    return &gfx_font_spleen;
}
