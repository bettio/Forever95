/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "text.h"

/* Past the edge of the plane the text cannot be seen anyway. */
static int32_t clamped(int64_t value)
{
    if (value > INT32_MAX) {
        return INT32_MAX;
    }
    if (value < INT32_MIN) {
        return INT32_MIN;
    }

    return (int32_t) value;
}

GfxFace gfx_face_plain(const GfxFont *font)
{
    GfxFace face = {font, 1, false, false, false, false};

    return face;
}

int32_t gfx_face_height(const GfxFace *face)
{
    return (int32_t) face->font->height * face->scale;
}

int32_t gfx_face_ascent(const GfxFace *face)
{
    return (int32_t) face->font->ascent * face->scale;
}

/* How far an italic moves cell row @p row to the right: (ascent - row) / 2 + 1, rounding down. */
static int32_t italic_shift(int32_t ascent, int32_t row)
{
    int32_t above = ascent - row;

    return (above >= 0 ? above / 2 : -((1 - above) / 2)) + 1;
}

int32_t gfx_face_overhang(const GfxFace *face)
{
    int32_t overhang = face->bold ? 1 : 0;

    if (face->italic) {
        overhang += italic_shift(gfx_face_ascent(face), 0);
    }

    return overhang;
}

int32_t gfx_face_average(const GfxFace *face)
{
    return (int32_t) face->font->average_width * face->scale + (face->bold ? 1 : 0);
}

int32_t gfx_face_advance(const GfxFace *face, uint8_t byte)
{
    return (int32_t) gfx_font_width(face->font, byte) * face->scale + (face->bold ? 1 : 0);
}

int32_t gfx_text_width(const GfxFace *face, const char *bytes, uint32_t length, const int32_t *dx)
{
    int64_t width = 0;

    for (uint32_t i = 0; i < length; i++) {
        width += dx != NULL ? dx[i] : gfx_face_advance(face, (uint8_t) bytes[i]);
    }

    return clamped(width);
}

GfxRect gfx_text_extent(const GfxFace *face, int32_t x, int32_t y, const char *bytes,
                        uint32_t length, const int32_t *dx)
{
    int64_t right = (int64_t) x + gfx_text_width(face, bytes, length, dx) + gfx_face_overhang(face);

    return gfx_rect(x, y, clamped(right), clamped((int64_t) y + gfx_face_height(face)));
}

static void fill(GfxSurface *surface, GfxRect area, uint32_t color)
{
    for (int32_t row = area.top; row < area.bottom; row++) {
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = area.left; column < area.right; column++) {
            pixels[column] = color;
        }
    }
}

/* Columns [from, to) of one row, inside the area. */
static void span(uint32_t *pixels, GfxRect area, int64_t from, int64_t to, uint32_t color)
{
    int64_t left = from > area.left ? from : area.left;
    int64_t right = to < area.right ? to : area.right;

    for (int64_t column = left; column < right; column++) {
        pixels[column] = color;
    }
}

static void draw_glyph(GfxSurface *surface, GfxRect area, int64_t pen, int32_t y,
                       const GfxFace *face, uint8_t byte, uint32_t color)
{
    uint32_t width = gfx_font_width(face->font, byte);
    uint32_t stride = (width + 7U) / 8U;
    const uint8_t *rows = gfx_font_rows(face->font, byte);
    int32_t scale = face->scale;
    int32_t ascent = gfx_face_ascent(face);
    /* What one pixel of the strike covers: the scale, and one more emboldened. */
    int32_t reach = scale + (face->bold ? 1 : 0);

    for (int32_t row = 0; row < gfx_face_height(face); row++) {
        int64_t at = (int64_t) y + row;

        if (at < area.top || at >= area.bottom) {
            continue;
        }

        const uint8_t *bits = rows + (uint32_t) (row / scale) * stride;
        int64_t left = pen + (face->italic ? italic_shift(ascent, row) : 0);
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) at);

        for (uint32_t column = 0; column < width; column++) {
            if ((bits[column / 8U] & (0x80U >> (column % 8U))) != 0) {
                int64_t from = left + (int64_t) column * scale;

                span(pixels, area, from, from + reach, color);
            }
        }
    }
}

/* A line across every advance, @p row rows below the top of the cell. */
static void rule(GfxSurface *surface, GfxRect area, int32_t x, int32_t y, int32_t width,
                 int32_t row, uint32_t color)
{
    int64_t at = (int64_t) y + row;

    if (at >= area.top && at < area.bottom) {
        span(gfx_surface_row(surface, (uint32_t) at), area, x, (int64_t) x + width, color);
    }
}

void gfx_draw_text(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                   const GfxFace *face, const char *bytes, uint32_t length, const int32_t *dx,
                   GfxColor foreground, const GfxColor *background)
{
    GfxRect limit = gfx_surface_bounds(surface);
    if (clip != NULL) {
        limit = gfx_rect_intersect(limit, *clip);
    }

    GfxRect area = gfx_rect_intersect(gfx_text_extent(face, x, y, bytes, length, dx), limit);
    if (gfx_rect_is_empty(area)) {
        return;
    }

    uint32_t color = gfx_surface_pack(surface, foreground);

    if (background != NULL) {
        fill(surface, area, gfx_surface_pack(surface, *background));
    }

    int64_t pen = x;

    for (uint32_t i = 0; i < length; i++) {
        uint8_t byte = (uint8_t) bytes[i];

        /* Past the right edge only a pen moved by dx could come back. */
        if (dx == NULL && pen >= area.right) {
            break;
        }
        draw_glyph(surface, area, pen, y, face, byte, color);
        pen += dx != NULL ? dx[i] : gfx_face_advance(face, byte);
    }

    int32_t width = gfx_text_width(face, bytes, length, dx);
    int32_t ascent = gfx_face_ascent(face);

    if (face->underline) {
        int32_t last = gfx_face_height(face) - 1;

        /* A face with one row of descent keeps it in the cell (PROVISIONAL). */
        rule(surface, area, x, y, width, ascent + 1 < last ? ascent + 1 : last, color);
    }
    if (face->strike_out) {
        int32_t above = ascent - (int32_t) face->font->internal_leading * face->scale;

        rule(surface, area, x, y, width, ascent - (above + 2) / 3, color);
    }
}
