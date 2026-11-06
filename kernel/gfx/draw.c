/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "draw.h"

#include "libk.h"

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

void gfx_mix_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color,
                  uint32_t mix)
{
    if (mix == 0 || mix == GFX_MIX_COPYPEN) {
        gfx_fill_rect(surface, clip, rect, color);
        return;
    }

    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));
    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    if (gfx_rect_is_empty(area)) {
        return;
    }

    uint32_t pen = gfx_surface_pack(surface, color);
    uint32_t channels = gfx_surface_pack(surface, GFX_RGB(0xFF, 0xFF, 0xFF));
    uint32_t table = mix - 1U;
    uint32_t span = (uint32_t) (area.right - area.left);

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y) + area.left;
        for (uint32_t x = 0; x < span; x++) {
            uint32_t destination = row[x];
            uint32_t mixed = 0;

            if ((table & 1U) != 0) {
                mixed |= ~pen & ~destination;
            }
            if ((table & 2U) != 0) {
                mixed |= ~pen & destination;
            }
            if ((table & 4U) != 0) {
                mixed |= pen & ~destination;
            }
            if ((table & 8U) != 0) {
                mixed |= pen & destination;
            }
            row[x] = (mixed & channels) | (destination & ~channels);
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

void gfx_invert_halftone(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t phase)
{
    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));
    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    uint32_t mask = gfx_surface_pack(surface, GFX_RGB(0xFF, 0xFF, 0xFF));

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = area.left + (int32_t) (((uint32_t) (area.left + y) + phase) & 1U);
             x < area.right; x += 2) {
            row[x] ^= mask;
        }
    }
}

void gfx_xor_halftone(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t phase,
                      GfxColor on, GfxColor off)
{
    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));
    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    uint32_t masks[2] = {gfx_surface_pack(surface, off), gfx_surface_pack(surface, on)};

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = area.left; x < area.right; x++) {
            row[x] ^= masks[((uint32_t) (x + y) + phase + 1U) & 1U];
        }
    }
}

void gfx_invert_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect)
{
    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));
    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    uint32_t mask = gfx_surface_pack(surface, GFX_RGB(0xFF, 0xFF, 0xFF));

    for (int32_t y = area.top; y < area.bottom; y++) {
        uint32_t *row = gfx_surface_row(surface, (uint32_t) y);

        for (int32_t x = area.left; x < area.right; x++) {
            row[x] ^= mask;
        }
    }
}

void gfx_copy_rect(GfxSurface *surface, GfxRect source, int32_t dx, int32_t dy)
{
    GfxRect bounds = gfx_surface_bounds(surface);
    GfxRect from = gfx_rect_intersect(source, bounds);
    GfxRect to = gfx_rect_intersect(
        gfx_rect(from.left + dx, from.top + dy, from.right + dx, from.bottom + dy), bounds);

    if (gfx_rect_is_empty(to)) {
        return;
    }

    uint32_t span = (uint32_t) (to.right - to.left) * GFX_BYTES_PER_PIXEL;
    int32_t rows = to.bottom - to.top;

    /* Moving down, the rows go bottom first, so none is read after it is written. */
    for (int32_t index = 0; index < rows; index++) {
        int32_t y = dy > 0 ? to.bottom - 1 - index : to.top + index;
        uint32_t *target = gfx_surface_row(surface, (uint32_t) y) + to.left;
        const uint32_t *origin = gfx_surface_row(surface, (uint32_t) (y - dy)) + (to.left - dx);

        memmove(target, origin, span);
    }
}
