/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "draw.h"

static int32_t max_i32(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

static int32_t min_i32(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

bool gfx_rect_is_empty(GfxRect rect)
{
    return rect.left >= rect.right || rect.top >= rect.bottom;
}

GfxRect gfx_rect_intersect(GfxRect a, GfxRect b)
{
    GfxRect shared = {max_i32(a.left, b.left), max_i32(a.top, b.top), min_i32(a.right, b.right),
                      min_i32(a.bottom, b.bottom)};

    if (gfx_rect_is_empty(shared)) {
        return gfx_rect(0, 0, 0, 0);
    }

    return shared;
}

GfxRect gfx_surface_bounds(const GfxSurface *surface)
{
    /* gfx_surface_init keeps both below 2^30, so neither turns negative. */
    return gfx_rect(0, 0, (int32_t) surface->width, (int32_t) surface->height);
}

void gfx_fill_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color)
{
    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));
    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    if (gfx_rect_is_empty(area)) {
        return;
    }

    uint32_t pixel = gfx_surface_pack(surface, color);
    uint32_t span = (uint32_t) (area.right - area.left);

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y) + area.left;
        for (uint32_t x = 0; x < span; x++) {
            row[x] = pixel;
        }
    }
}

void gfx_draw_hline(GfxSurface *surface, const GfxRect *clip, int32_t left, int32_t right,
                    int32_t y, GfxColor color)
{
    if (y == INT32_MAX) {
        return;
    }

    gfx_fill_rect(surface, clip, gfx_rect(left, y, right, y + 1), color);
}

void gfx_draw_vline(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t top,
                    int32_t bottom, GfxColor color)
{
    if (x == INT32_MAX) {
        return;
    }

    gfx_fill_rect(surface, clip, gfx_rect(x, top, x + 1, bottom), color);
}

void gfx_frame_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color)
{
    if (gfx_rect_is_empty(rect)) {
        return;
    }

    gfx_draw_hline(surface, clip, rect.left, rect.right, rect.top, color);
    gfx_draw_hline(surface, clip, rect.left, rect.right, rect.bottom - 1, color);
    gfx_draw_vline(surface, clip, rect.left, rect.top + 1, rect.bottom - 1, color);
    gfx_draw_vline(surface, clip, rect.right - 1, rect.top + 1, rect.bottom - 1, color);
}
