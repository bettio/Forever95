/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "text.h"

/* Past the edge of the plane the text cannot be seen anyway. */
static int32_t clamped(int64_t value)
{
    return value > INT32_MAX ? INT32_MAX : (int32_t) value;
}

GfxRect gfx_text_extent(const GfxFont *font, int32_t x, int32_t y, const char *bytes,
                        uint32_t length)
{
    int64_t right = x;

    for (uint32_t i = 0; i < length; i++) {
        right += gfx_font_width(font, (uint8_t) bytes[i]);
    }

    return gfx_rect(x, y, clamped(right), clamped((int64_t) y + font->height));
}

static void draw_glyph(GfxSurface *surface, GfxRect area, int32_t x, int32_t y, const uint8_t *rows,
                       uint32_t width, uint32_t foreground, uint32_t background, bool opaque)
{
    uint32_t stride = (width + 7U) / 8U;

    for (int32_t row = area.top; row < area.bottom; row++) {
        const uint8_t *bits = rows + (uint32_t) (row - y) * stride;
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = area.left; column < area.right; column++) {
            uint32_t at = (uint32_t) (column - x);
            bool set = (bits[at / 8U] & (0x80U >> (at % 8U))) != 0;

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

    GfxRect extent = gfx_rect_intersect(gfx_text_extent(font, x, y, bytes, length), limit);
    if (gfx_rect_is_empty(extent)) {
        return;
    }

    uint32_t packed_foreground = gfx_surface_pack(surface, foreground);
    uint32_t packed_background = background != NULL ? gfx_surface_pack(surface, *background) : 0;
    int64_t cell_left = x;

    for (uint32_t i = 0; i < length && cell_left < extent.right; i++) {
        uint8_t byte = (uint8_t) bytes[i];
        uint32_t width = gfx_font_width(font, byte);
        int64_t cell_right = cell_left + width;

        if (cell_right > extent.left && width != 0) {
            GfxRect cell = gfx_rect((int32_t) cell_left, y, clamped(cell_right), y + font->height);
            GfxRect area = gfx_rect_intersect(cell, extent);

            if (!gfx_rect_is_empty(area)) {
                draw_glyph(surface, area, cell.left, y, gfx_font_rows(font, byte), width,
                           packed_foreground, packed_background, background != NULL);
            }
        }
        cell_left = cell_right;
    }
}
