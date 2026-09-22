/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "text.h"

GfxRect gfx_text_extent(const GfxFont *font, int32_t x, int32_t y, uint32_t length)
{
    int64_t right = (int64_t) x + (int64_t) length * font->width;
    int64_t bottom = (int64_t) y + font->height;

    /* Past the edge of the plane the text cannot be seen anyway. */
    if (right > INT32_MAX) {
        right = INT32_MAX;
    }
    if (bottom > INT32_MAX) {
        bottom = INT32_MAX;
    }

    return gfx_rect(x, y, (int32_t) right, (int32_t) bottom);
}

static void draw_cell(GfxSurface *surface, GfxRect area, int32_t x, int32_t y, const uint8_t *glyph,
                      uint32_t foreground, uint32_t background, bool opaque)
{
    for (int32_t row = area.top; row < area.bottom; row++) {
        uint32_t bits = glyph[row - y];
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = area.left; column < area.right; column++) {
            bool set = (bits & (0x80U >> (column - x))) != 0;
            if (set) {
                pixels[column] = foreground;
            } else if (opaque) {
                pixels[column] = background;
            }
        }
    }
}

void gfx_draw_text(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                   const GfxFont *font, const char *bytes, uint32_t length, GfxColor foreground,
                   const GfxColor *background)
{
    GfxRect limit = gfx_surface_bounds(surface);
    if (clip != NULL) {
        limit = gfx_rect_intersect(limit, *clip);
    }

    GfxRect extent = gfx_rect_intersect(gfx_text_extent(font, x, y, length), limit);
    if (gfx_rect_is_empty(extent)) {
        return;
    }

    uint32_t packed_foreground = gfx_surface_pack(surface, foreground);
    uint32_t packed_background = background != NULL ? gfx_surface_pack(surface, *background) : 0;

    /* Skip the cells wholly left of what can be seen without touching them. */
    uint32_t first = 0;
    if (extent.left > x) {
        first = ((uint32_t) extent.left - (uint32_t) x) / font->width;
    }

    for (uint32_t i = first; i < length; i++) {
        int64_t cell_left = (int64_t) x + (int64_t) i * font->width;
        if (cell_left >= extent.right) {
            break;
        }

        int64_t cell_right = cell_left + font->width;
        if (cell_right > INT32_MAX) {
            cell_right = INT32_MAX;
        }

        GfxRect cell = gfx_rect((int32_t) cell_left, y, (int32_t) cell_right, y + font->height);
        GfxRect area = gfx_rect_intersect(cell, extent);
        if (gfx_rect_is_empty(area)) {
            continue;
        }

        draw_cell(surface, area, cell.left, y, gfx_font_glyph(font, (uint8_t) bytes[i]),
                  packed_foreground, packed_background, background != NULL);
    }
}
