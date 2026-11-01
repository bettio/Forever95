/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "icon.h"

#include <stddef.h>

/* The build converts the pictures, so the kernel never reads an icon file (as font.c's font). */
static const GfxIcon system_icons[GfxIconCount] = {
#include "gfx_icons_system.inc"
};

const GfxIcon *gfx_icon_system(gfx_icon_id_t id)
{
    return id < GfxIconCount ? &system_icons[id] : NULL;
}

bool gfx_icon_pixel(const GfxIcon *icon, uint32_t x, uint32_t y, uint32_t *color_out)
{
    uint32_t pixel = icon->pixels[y * GFX_ICON_SIZE + x];

    *color_out = pixel & 0x00FFFFFFU;

    return (pixel & GFX_ICON_OPAQUE) != 0;
}

uint32_t gfx_icon_run(const GfxIcon *icon, uint32_t x, uint32_t y)
{
    const uint32_t *row = &icon->pixels[y * GFX_ICON_SIZE];
    uint32_t end = x + 1;

    while (end < GFX_ICON_SIZE && row[end] == row[x]) {
        end++;
    }

    return end - x;
}
