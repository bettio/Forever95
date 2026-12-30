/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "shape.h"

#include <stddef.h>

static int32_t min_i32(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static int32_t max_i32(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

static int32_t abs_i32(int32_t value)
{
    return value < 0 ? -value : value;
}

/* Rounded to nearest, a tie going to the smaller value (Q14GDI l_half). */
static int32_t round_ratio(int32_t numerator, int32_t denominator)
{
    int32_t twice = 2 * numerator - denominator;
    int32_t steps = 2 * denominator;
    int32_t quotient = twice / steps;

    /* The ceiling of twice / steps, whose sign C's division does not respect. */
    if (twice % steps != 0 && twice > 0) {
        quotient++;
    }

    return quotient;
}

/*
 * A steep line's column offset from its top, rounded to nearest, a tie going
 * towards the top's column: the smaller x when x grows with y, the larger
 * when it falls (Q66GDI ln_sdn and ln_pdn; Q14GDI l_steep).
 */
static int32_t steep_offset(int32_t dx, int32_t step, int32_t dy)
{
    return dx < 0 ? -round_ratio(-dx * step, dy) : round_ratio(dx * step, dy);
}

static void put_run(GfxSurface *surface, const GfxRect *clip, int32_t left, int32_t right,
                    int32_t y, GfxColor color, uint32_t mix)
{
    gfx_mix_rect(surface, clip, gfx_rect(left, y, right + 1, y + 1), color, mix);
}

/*
 * The brush's part of a shape: its colour, or a hatched or patterned
 * brush's cell at each pixel, lined up on the brush's origin (Q52BMP2,
 * rect_h, ell_h and poly_h, rect_p and ell_p).
 */
static void brush_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                       const GfxShapeStyle *style)
{
    if (style->pattern == NULL) {
        gfx_mix_rect(surface, clip, rect, style->brush, style->mix);
        return;
    }

    GfxRect area = gfx_rect_intersect(rect, gfx_surface_bounds(surface));

    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }
    for (int32_t y = area.top; y < area.bottom; y++) {
        for (int32_t x = area.left; x < area.right; x++) {
            gfx_mix_rect(surface, NULL, gfx_rect(x, y, x + 1, y + 1),
                         gfx_brush_at(style->pattern, x, y), style->mix);
        }
    }
}

static void brush_run(GfxSurface *surface, const GfxRect *clip, int32_t left, int32_t right,
                      int32_t y, const GfxShapeStyle *style)
{
    brush_rect(surface, clip, gfx_rect(left, y, right + 1, y + 1), style);
}

uint32_t gfx_line_length(int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    int32_t dx = abs_i32(x1 - x0);
    int32_t dy = abs_i32(y1 - y0);

    return (uint32_t) (dx >= dy ? dx : dy);
}

/*
 * gfx_draw_line walks from the lower end of the major axis; a line drawn from
 * the other end has the same pixels, met in the other order, and leaves out
 * the lower end instead.
 */
void gfx_line_point(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t index, int32_t *x_out,
                    int32_t *y_out)
{
    int32_t length = (int32_t) gfx_line_length(x0, y0, x1, y1);

    if (abs_i32(x1 - x0) >= abs_i32(y1 - y0)) {
        int32_t step = x0 < x1 ? (int32_t) index : length - (int32_t) index;
        int32_t ax = x0 < x1 ? x0 : x1;
        int32_t ay = x0 < x1 ? y0 : y1;
        int32_t dy = x0 < x1 ? y1 - y0 : y0 - y1;

        *x_out = ax + step;
        *y_out = ay + round_ratio(dy * step, length);
    } else {
        int32_t step = y0 < y1 ? (int32_t) index : length - (int32_t) index;
        int32_t ay = y0 < y1 ? y0 : y1;
        int32_t ax = y0 < y1 ? x0 : x1;
        int32_t dx = y0 < y1 ? x1 - x0 : x0 - x1;

        *y_out = ay + step;
        *x_out = ax + steep_offset(dx, step, length);
    }
}

void gfx_draw_line(GfxSurface *surface, const GfxRect *clip, int32_t x0, int32_t y0, int32_t x1,
                   int32_t y1, GfxColor color, uint32_t mix)
{
    /*
     * A line to the point it starts from draws nothing: the point drawn to
     * is left out, and it is the only one (Q14GDI and Q52BMP2 at 24 bits; the
     * old 8-bit screen lit it).
     */
    if (x0 == x1 && y0 == y1) {
        return;
    }

    /*
     * Walked from the lower end of the major axis, so both directions set the
     * same pixels; only the point the line is drawn to is left out.
     */
    if (abs_i32(x1 - x0) >= abs_i32(y1 - y0)) {
        int32_t ax = x0 < x1 ? x0 : x1;
        int32_t ay = x0 < x1 ? y0 : y1;
        int32_t dx = abs_i32(x1 - x0);
        int32_t dy = x0 < x1 ? y1 - y0 : y0 - y1;

        for (int32_t step = 0; step <= dx; step++) {
            int32_t x = ax + step;
            int32_t y = ay + round_ratio(dy * step, dx);

            if (x != x1 || y != y1) {
                put_run(surface, clip, x, x, y, color, mix);
            }
        }
    } else {
        int32_t ay = y0 < y1 ? y0 : y1;
        int32_t ax = y0 < y1 ? x0 : x1;
        int32_t dy = abs_i32(y1 - y0);
        int32_t dx = y0 < y1 ? x1 - x0 : x0 - x1;

        for (int32_t step = 0; step <= dy; step++) {
            int32_t y = ay + step;
            int32_t x = ax + steep_offset(dx, step, dy);

            if (x != x1 || y != y1) {
                put_run(surface, clip, x, x, y, color, mix);
            }
        }
    }
}

/*
 * A wide pen covers width pixels across, starting width / 2 before the point
 * (Q14GDI w2_h..w5_h, w4_zero).
 */
static void pen_square(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t y,
                       uint32_t width, GfxColor color, uint32_t mix)
{
    int32_t before = (int32_t) (width / 2);
    int32_t after = (int32_t) ((width - 1) / 2);

    gfx_mix_rect(surface, clip, gfx_rect(x - before, y - before, x + after + 1, y + after + 1),
                 color, mix);
}

void gfx_draw_wide_line(GfxSurface *surface, const GfxRect *clip, int32_t x0, int32_t y0,
                        int32_t x1, int32_t y1, uint32_t width, GfxColor color, uint32_t mix)
{
    if (width <= 1) {
        gfx_draw_line(surface, clip, x0, y0, x1, y1, color, mix);
        return;
    }

    int32_t before = (int32_t) (width / 2);
    int32_t after = (int32_t) ((width - 1) / 2);

    if (x0 == x1 || y0 == y1) {
        gfx_mix_rect(surface, clip,
                     gfx_rect(min_i32(x0, x1) - before, min_i32(y0, y1) - before,
                              max_i32(x0, x1) + after + 1, max_i32(y0, y1) + after + 1),
                     color, mix);
        return;
    }

    /*
     * PROVISIONAL: a slanted wide line is the pen swept along the one-pixel
     * line. Windows 95's is wider across a diagonal (Q14GDI w3_d).
     */
    int32_t dx = x1 - x0;
    int32_t dy = y1 - y0;
    int32_t steps = max_i32(abs_i32(dx), abs_i32(dy));

    for (int32_t step = 0; step <= steps; step++) {
        int32_t x = abs_i32(dx) >= abs_i32(dy) ? x0 + (dx < 0 ? -step : step)
                                               : x0 + round_ratio(dx * step, steps);
        int32_t y = abs_i32(dx) >= abs_i32(dy) ? y0 + round_ratio(dy * step, steps)
                                               : y0 + (dy < 0 ? -step : step);

        pen_square(surface, clip, x, y, width, color, mix);
    }
}

static GfxRect normalised(GfxRect rect)
{
    return gfx_rect(min_i32(rect.left, rect.right), min_i32(rect.top, rect.bottom),
                    max_i32(rect.left, rect.right), max_i32(rect.top, rect.bottom));
}

/* From one side of a box to the other, which may be further than an int says. */
static uint32_t extent_of(int32_t from, int32_t to)
{
    return (uint32_t) to - (uint32_t) from;
}

static bool drawable(GfxRect box)
{
    return extent_of(box.left, box.right) <= GFX_SHAPE_MAX_EXTENT &&
           extent_of(box.top, box.bottom) <= GFX_SHAPE_MAX_EXTENT;
}

void gfx_draw_rectangle(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                        const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);
    bool filled = style->has_brush && drawable(box);

    /* Without a pen the brush stops one short on the right and at the bottom (r_fill). */
    if (style->pen_width == 0) {
        if (filled) {
            brush_rect(surface, clip, gfx_rect(box.left, box.top, box.right - 1, box.bottom - 1),
                       style);
        }
        return;
    }

    /* A one-pixel box has no outline to draw and no inside (r_1). */
    if (style->pen_width == 1 &&
        (extent_of(box.left, box.right) < 2 || extent_of(box.top, box.bottom) < 2)) {
        return;
    }

    /* Each edge is centred on left, top, right - 1 and bottom - 1 (r_w2..r_w4). */
    int32_t before = (int32_t) (style->pen_width / 2);
    int32_t after = (int32_t) ((style->pen_width - 1) / 2);
    int32_t left = box.left;
    int32_t top = box.top;
    int32_t right = box.right - 1;
    int32_t bottom = box.bottom - 1;

    if (filled) {
        brush_rect(surface, clip,
                   gfx_rect(left + after + 1, top + after + 1, right - before, bottom - before),
                   style);
    }

    /* The sides stop at the top and bottom edges, so no pixel is mixed twice. */
    GfxRect edges[4] = {
        gfx_rect(left - before, top - before, right + after + 1, top + after + 1),
        gfx_rect(left - before, bottom - before, right + after + 1, bottom + after + 1),
        gfx_rect(left - before, top + after + 1, left + after + 1, bottom - before),
        gfx_rect(right - before, top + after + 1, right + after + 1, bottom - before),
    };

    for (size_t index = 0; index < sizeof(edges) / sizeof(edges[0]); index++) {
        gfx_mix_rect(surface, clip, edges[index], style->pen, style->mix);
    }
}

/*
 * This midpoint walk draws every ellipse, round corner and elliptic region
 * that Windows 95 was seen to draw (Q14GDI, Q36RGN, Q66GDI, Q100GSHP,
 * Q119MDR; ADR-812). Where the curve is the flatter way it goes on by a
 * column, below that by a row, and the point half-way between the next two
 * pixels says which of them is nearer.
 *
 * One term is not the textbook's. outside is four times
 *     down^2 x^2 + across^2 y^2 - across^2 down^2,
 * and the half pixel's own square would add across^2 to it in the flatter
 * part and down^2 below. With across * down in both, where outside starts
 * here, the pictures are Windows 95's. PROVISIONAL: the smaller of the two
 * squares, in its place, draws every measured shape too.
 */
static void corner_step(GfxCorner *corner)
{
    int32_t across_squared = corner->across * corner->across;
    int32_t down_squared = corner->down * corner->down;
    int64_t to_side = 4 * (int64_t) down_squared * (2 * corner->x + 1);
    int64_t to_middle = 4 * (int64_t) across_squared * (2 * corner->y - 1);
    bool side = true;
    bool down = true;

    if ((int64_t) across_squared * corner->y > (int64_t) down_squared * (corner->x + 1)) {
        down = corner->outside + to_side - 4 * (int64_t) across_squared * corner->y >= 0;
    } else {
        side = corner->outside - to_middle + 4 * (int64_t) down_squared * corner->x < 0;
    }

    if (side) {
        corner->outside += to_side;
        corner->x++;
    }
    if (down) {
        corner->outside -= to_middle;
        corner->y--;
    }
}

void gfx_corner_begin(GfxCorner *corner, int32_t width, int32_t height, int32_t corner_width,
                      int32_t corner_height)
{
    corner->across = min_i32(corner_width, width - 1) / 2;
    corner->down = min_i32(corner_height, height - 1) / 2;
    corner->x = 0;
    corner->y = corner->down;
    corner->outside = (int64_t) corner->across * corner->down;
    if (corner->across <= 0 || corner->down <= 0) {
        corner->y = -1;
    }

    /* The row above the first would start past the middle, so that the first is all outline. */
    corner->first = (width - 1) / 2 + 1;
    corner->last = corner->first;
}

void gfx_corner_next(GfxCorner *corner)
{
    int32_t above = corner->first;
    int32_t row = corner->y;

    corner->first = 0;
    if (row >= 0) {
        int32_t reach = corner->x;

        while (row > 0 && corner->y == row) {
            reach = corner->x;
            corner_step(corner);
        }
        if (row == 0) {
            corner->y = -1;
        }
        corner->first = corner->across - reach;
    }
    corner->last = max_i32(above - 1, corner->first);
}

typedef struct Span
{
    int32_t left;
    int32_t right;
} Span;

/* The pen's part of one row of a shape: what @p inside leaves of @p whole. */
static void pen_row(GfxSurface *surface, const GfxRect *clip, int32_t y, Span whole, Span inside,
                    const GfxShapeStyle *style)
{
    if (inside.left > inside.right) {
        put_run(surface, clip, whole.left, whole.right, y, style->pen, style->mix);
        return;
    }

    put_run(surface, clip, whole.left, inside.left - 1, y, style->pen, style->mix);
    put_run(surface, clip, inside.right + 1, whole.right, y, style->pen, style->mix);
}

/* The outline a one-pixel pen draws (e_10, o_8). */
static void draw_outline(GfxSurface *surface, const GfxRect *clip, GfxRect box,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    int32_t height = box.bottom - box.top;
    GfxCorner corner;

    gfx_corner_begin(&corner, box.right - box.left, height, corner_width, corner_height);
    for (int32_t row = 0; 2 * row < height; row++) {
        gfx_corner_next(&corner);

        Span whole = {box.left + corner.first, box.right - 1 - corner.first};
        Span inside = {box.left + corner.last + 1, box.right - 2 - corner.last};
        int32_t mirror = height - 1 - row;

        pen_row(surface, clip, box.top + row, whole, inside, style);
        if (mirror != row) {
            pen_row(surface, clip, box.top + mirror, whole, inside, style);
        }
    }
}

static void band_row(GfxSurface *surface, const GfxRect *clip, int32_t y, Span whole, Span inside,
                     const GfxShapeStyle *style)
{
    if (style->has_brush) {
        brush_run(surface, clip, inside.left, inside.right, y, style);
    }
    pen_row(surface, clip, y, whole, inside, style);
}

/* A row of a shape with no outline (GfxCorner), @p inset columns in on both sides. */
static Span inset_span(GfxRect box, int32_t inset)
{
    Span span = {box.left + inset, box.right - 2 - inset};

    return span;
}

/*
 * A pen of @p width draws a band between two shapes with no outline, whose
 * boxes and corners are its width apart, and the brush fills the inner one
 * (Q14GDI e_w2 and e_w3, Q100GSHP w3_8). A pen of no width leaves all to the
 * brush (e_fill).
 */
static void draw_band(GfxSurface *surface, const GfxRect *clip, GfxRect box, int32_t width,
                      int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    int32_t before = width / 2;
    int32_t after = (width + 1) / 2;
    GfxRect outer =
        gfx_rect(box.left - before, box.top - before, box.right + after, box.bottom + after);
    GfxRect inner =
        gfx_rect(box.left + after, box.top + after, box.right - before, box.bottom - before);
    int32_t last = outer.bottom - outer.top - 1;
    GfxCorner around;
    GfxCorner within;

    gfx_corner_begin(&around, outer.right - outer.left, last + 1, corner_width + width,
                     corner_height + width);
    gfx_corner_begin(&within, inner.right - inner.left, inner.bottom - inner.top,
                     corner_width - width, corner_height - width);

    for (int32_t row = 0; 2 * row <= last; row++) {
        Span none = {0, -1};
        Span upper = none;
        Span lower = none;

        gfx_corner_next(&around);
        if (row >= width) {
            gfx_corner_next(&within);
            upper = inset_span(inner, within.first);
        }
        if (row > width) {
            lower = inset_span(inner, within.last);
        }

        /* The middle row, where there is one, is the lower half's. */
        if (2 * row < last) {
            band_row(surface, clip, outer.top + row, inset_span(outer, around.first), upper, style);
        }
        if (row > 0) {
            band_row(surface, clip, outer.top + last - row, inset_span(outer, around.last), lower,
                     style);
        }
    }
}

static void draw_rounded(GfxSurface *surface, const GfxRect *clip, GfxRect box,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    /* A box under 2 by 2 draws nothing (e_1). */
    if (box.right - box.left < 2 || box.bottom - box.top < 2) {
        return;
    }

    if (style->pen_width != 1) {
        int32_t width = style->pen_width < GFX_SHAPE_MAX_EXTENT ? (int32_t) style->pen_width
                                                                : GFX_SHAPE_MAX_EXTENT;

        draw_band(surface, clip, box, width, corner_width, corner_height, style);
        return;
    }

    /*
     * The outline goes over what the brush fills without a pen, so that a mix
     * takes the pixels under both of them twice (Q100GDI xell and nell).
     */
    if (style->has_brush) {
        draw_band(surface, clip, box, 0, corner_width, corner_height, style);
    }
    draw_outline(surface, clip, box, corner_width, corner_height, style);
}

void gfx_draw_ellipse(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                      const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);

    if (drawable(box)) {
        draw_rounded(surface, clip, box, box.right - box.left, box.bottom - box.top, style);
    }
}

/* A corner's size, given with either sign, no larger than the side it is on. */
static int32_t corner_on(int32_t corner, int32_t side)
{
    uint32_t size = corner < 0 ? 0U - (uint32_t) corner : (uint32_t) corner;

    return size < (uint32_t) side ? (int32_t) size : side;
}

void gfx_draw_round_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    if (corner_width == 0 || corner_height == 0) {
        gfx_draw_rectangle(surface, clip, rect, style);
        return;
    }

    GfxRect box = normalised(rect);

    if (drawable(box)) {
        draw_rounded(surface, clip, box, corner_on(corner_width, box.right - box.left),
                     corner_on(corner_height, box.bottom - box.top), style);
    }
}

/*
 * The column where an edge meets row @p y. One that crosses at least as many
 * rows as columns is met at the row's top, to the nearest column, halves up.
 * One that crosses more columns than rows is met at the last pixel that a line
 * drawn along it has on the row, and on its first row where it begins: that
 * draws every polygon Windows 95 was asked for (Q100GSHP, Q113GDI, Q119PTH).
 * Coordinates are 16 bits wide, as Windows 95's GDI has them.
 */
static int32_t edge_column(GfxPoint top, GfxPoint bottom, int32_t y)
{
    bool leftwards = bottom.x < top.x;
    uint32_t across = (uint32_t) (leftwards ? top.x - bottom.x : bottom.x - top.x);
    uint32_t down = (uint32_t) (bottom.y - top.y);
    uint32_t walked = across * (uint32_t) (y - top.y);
    uint32_t columns = walked / down;
    /* What is left of a column, in halves of a row's share of the edge. */
    uint32_t rest = 2U * (walked % down);

    if (across > down) {
        columns = y == top.y ? 0U : columns + (rest + across - 1U) / (2U * down);
    } else if (leftwards ? rest > down : rest >= down) {
        columns++;
    }

    return leftwards ? top.x - (int32_t) columns : top.x + (int32_t) columns;
}

/* Where each row's top meets the edges, from the left. */
static int32_t polygon_crossings[GFX_POLYGON_MAX_POINTS];
/* Each crossing's edge: 1 going down the screen, -1 going up. */
static int32_t polygon_directions[GFX_POLYGON_MAX_POINTS];

/* Row @p y's crossings with a polygon's edges, put among the @p crossings there already are. */
static uint32_t cross_edges(const GfxPoint *points, uint32_t count, int32_t y, uint32_t crossings)
{
    for (uint32_t index = 0; index < count; index++) {
        GfxPoint from = points[index];
        GfxPoint to = points[(index + 1U) % count];

        if (from.y == to.y || y < min_i32(from.y, to.y) || y >= max_i32(from.y, to.y)) {
            continue;
        }

        bool down = from.y < to.y;
        int32_t column = down ? edge_column(from, to, y) : edge_column(to, from, y);
        uint32_t at = crossings++;

        while (at > 0 && polygon_crossings[at - 1U] > column) {
            polygon_crossings[at] = polygon_crossings[at - 1U];
            polygon_directions[at] = polygon_directions[at - 1U];
            at--;
        }
        polygon_crossings[at] = column;
        polygon_directions[at] = down ? 1 : -1;
    }

    return crossings;
}

void gfx_polygons_runs(const GfxPoint *points, const uint32_t *counts, uint32_t polygons,
                       bool winding,
                       void (*emit)(void *context, int32_t y, int32_t left, int32_t right),
                       void *context)
{
    int32_t top = points[0].y;
    int32_t bottom = points[0].y;
    uint32_t total = 0;

    for (uint32_t polygon = 0; polygon < polygons; polygon++) {
        total += counts[polygon];
    }
    for (uint32_t index = 1; index < total; index++) {
        top = min_i32(top, points[index].y);
        bottom = max_i32(bottom, points[index].y);
    }

    for (int32_t y = top; y < bottom; y++) {
        uint32_t crossings = 0;
        uint32_t first = 0;

        for (uint32_t polygon = 0; polygon < polygons; polygon++) {
            crossings = cross_edges(&points[first], counts[polygon], y, crossings);
            first += counts[polygon];
        }

        if (!winding) {
            for (uint32_t index = 0; index + 1U < crossings; index += 2U) {
                if (polygon_crossings[index] < polygon_crossings[index + 1U]) {
                    emit(context, y, polygon_crossings[index], polygon_crossings[index + 1U] - 1);
                }
            }
            continue;
        }

        int32_t around = 0;
        int32_t start = 0;

        for (uint32_t index = 0; index < crossings; index++) {
            int32_t before = around;

            around += polygon_directions[index];
            if (before == 0 && around != 0) {
                start = polygon_crossings[index];
            } else if (before != 0 && around == 0 && start < polygon_crossings[index]) {
                emit(context, y, start, polygon_crossings[index] - 1);
            }
        }
    }
}

void gfx_polygon_runs(const GfxPoint *points, uint32_t count, bool winding,
                      void (*emit)(void *context, int32_t y, int32_t left, int32_t right),
                      void *context)
{
    gfx_polygons_runs(points, &count, 1, winding, emit, context);
}

/* What a fill's runs are brushed into. */
typedef struct PolygonFill
{
    GfxSurface *surface;
    const GfxRect *clip;
    const GfxShapeStyle *style;
} PolygonFill;

static void fill_run(void *context, int32_t y, int32_t left, int32_t right)
{
    const PolygonFill *fill = context;

    brush_run(fill->surface, fill->clip, left, right, y, fill->style);
}

void gfx_draw_polyline(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                       uint32_t count, const GfxShapeStyle *style)
{
    if (count < 2U || count > GFX_POLYGON_MAX_POINTS || style->pen_width == 0) {
        return;
    }

    for (uint32_t index = 0; index + 1U < count; index++) {
        GfxPoint from = points[index];
        GfxPoint to = points[index + 1U];

        if (style->pen_width == 1) {
            gfx_draw_line(surface, clip, from.x, from.y, to.x, to.y, style->pen, style->mix);
        } else {
            gfx_draw_wide_line(surface, clip, from.x, from.y, to.x, to.y, style->pen_width,
                               style->pen, style->mix);
        }
    }
}

/* A polygon's sides, the last back to where the first began. */
static void draw_sides(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                       uint32_t count, const GfxShapeStyle *style)
{
    for (uint32_t index = 0; index < count; index++) {
        GfxPoint from = points[index];
        GfxPoint to = points[(index + 1U) % count];

        if (style->pen_width == 1) {
            gfx_draw_line(surface, clip, from.x, from.y, to.x, to.y, style->pen, style->mix);
        } else {
            gfx_draw_wide_line(surface, clip, from.x, from.y, to.x, to.y, style->pen_width,
                               style->pen, style->mix);
        }
    }
}

void gfx_draw_polygons(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                       const uint32_t *counts, uint32_t polygons, const GfxShapeStyle *style)
{
    PolygonFill fill = {surface, clip, style};
    uint32_t total = 0;

    for (uint32_t index = 0; index < polygons; index++) {
        if (counts[index] < 2U || counts[index] > GFX_POLYGON_MAX_POINTS - total) {
            return;
        }
        total += counts[index];
    }
    if (total == 0) {
        return;
    }
    if (style->has_brush) {
        gfx_polygons_runs(points, counts, polygons, style->winding, fill_run, &fill);
    }
    for (uint32_t index = 0; style->pen_width != 0 && index < polygons; index++) {
        draw_sides(surface, clip, points, counts[index], style);
        points += counts[index];
    }
}

void gfx_draw_polygon(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                      uint32_t count, const GfxShapeStyle *style)
{
    gfx_draw_polygons(surface, clip, points, &count, 1, style);
}

/*
 * Where a pixel of an ellipse's outline stands, counted counterclockwise
 * from the right: its quarter, then the rows from the box's top or bottom
 * and the columns from its middle, backwards in the two quarters that are
 * walked from the side. One on the box's middle column is the right half's,
 * one on its middle row the upper half's (PROVISIONAL: no arc was seen to
 * end there).
 */
#define PLACE_COLUMN_BITS 15U
#define PLACE_QUARTER_BITS 29U
#define PLACE_MASK ((4U << PLACE_QUARTER_BITS) - 1U)

static uint32_t outline_place(bool right, bool upper, int32_t row, int32_t column)
{
    uint32_t quarter_mask = (1U << PLACE_QUARTER_BITS) - 1U;
    uint32_t quarter = upper ? (right ? 0U : 1U) : (right ? 3U : 2U);
    uint32_t along = ((uint32_t) row << PLACE_COLUMN_BITS) +
                     ((1U << PLACE_COLUMN_BITS) - 1U - (uint32_t) column);

    if (right == upper) {
        along = quarter_mask - along;
    }

    return quarter << PLACE_QUARTER_BITS | along;
}

/* A pixel of an ellipse's outline: its quarter, and where it stands from the box's corner there. */
typedef struct OutlinePixel
{
    bool right;
    bool upper;
    int32_t row;
    int32_t column;
} OutlinePixel;

/*
 * The pixel of an ellipse's outline that a radial meets: in the first row
 * from the top or the bottom whose end the radial does not pass outside of,
 * the pixel nearest to the radial. A radial that is the flatter way counts
 * half a row nearer to the middle. PROVISIONAL (ADR-812): it holds every
 * radial through a pixel of the outline, as Visual Basic's are, and all
 * but three of the 31 measured ones, which are a pixel off; no rule that
 * holds those three too has been found.
 */
static OutlinePixel radial_pixel(GfxRect box, GfxPoint point)
{
    int32_t width_span = box.right - box.left - 1;
    int32_t height_span = box.bottom - box.top - 1;
    /* From here on everything is twice its size: the centre may be between two pixels. */
    int64_t dx = 2 * (int64_t) point.x - ((int64_t) box.left + box.right - 1);
    int64_t dy = 2 * (int64_t) point.y - ((int64_t) box.top + box.bottom - 1);
    bool right = dx >= 0;
    bool upper = dy <= 0;
    GfxCorner corner;
    int32_t row = 0;

    dx = right ? dx : -dx;
    dy = upper ? -dy : dy;

    int32_t slack = dy * width_span <= dx * height_span ? 1 : 0;

    gfx_corner_begin(&corner, width_span + 1, height_span + 1, width_span + 1, height_span + 1);
    gfx_corner_next(&corner);
    /* It stops at the box's middle, if not before: there the outline is at the box's side. */
    while ((width_span - 2 * corner.first) * dy < (height_span - 2 * row - slack) * dx) {
        gfx_corner_next(&corner);
        row++;
    }

    int32_t column = corner.first;

    while (column < corner.last &&
           (width_span - 2 * column - 1) * dy > (height_span - 2 * row) * dx) {
        column++;
    }

    return (OutlinePixel) {right, upper, row, column};
}

static uint32_t place_of(OutlinePixel pixel)
{
    return outline_place(pixel.right, pixel.upper, pixel.row, pixel.column);
}

static GfxPoint point_of(GfxRect box, OutlinePixel pixel)
{
    return (GfxPoint) {pixel.right ? box.right - 1 - pixel.column : box.left + pixel.column,
                       pixel.upper ? box.top + pixel.row : box.bottom - 1 - pixel.row};
}

typedef struct Arc
{
    uint32_t start;
    /* How many places on from the start the arc ends. */
    uint32_t length;
} Arc;

static bool on_arc(const Arc *arc, uint32_t place)
{
    return ((place - arc->start) & PLACE_MASK) < arc->length;
}

/* A pixel of the outline and its mirrors, each drawn if the arc has it. */
static void draw_arc_pixels(GfxSurface *surface, const GfxRect *clip, GfxRect box, const Arc *arc,
                            int32_t row, int32_t column, const GfxShapeStyle *style)
{
    bool middle_column = box.left + column == box.right - 1 - column;
    bool middle_row = box.top + row == box.bottom - 1 - row;

    for (uint32_t mirror = 0; mirror < 4U; mirror++) {
        bool right = (mirror & 1U) != 0;
        bool upper = (mirror & 2U) != 0;

        if ((middle_column && !right) || (middle_row && !upper) ||
            !on_arc(arc, outline_place(right, upper, row, column))) {
            continue;
        }

        int32_t x = right ? box.right - 1 - column : box.left + column;
        int32_t y = upper ? box.top + row : box.bottom - 1 - row;

        if (style->pen_width == 1) {
            put_run(surface, clip, x, x, y, style->pen, style->mix);
        } else {
            /* PROVISIONAL: a wide pen is swept along the one-pixel outline. */
            pen_square(surface, clip, x, y, style->pen_width, style->pen, style->mix);
        }
    }
}

/* From one radial's pixel, which is in, to the other's, which is not; the whole outline for one. */
static Arc arc_between(OutlinePixel start, OutlinePixel end)
{
    Arc arc = {place_of(start), PLACE_MASK + 1U};
    uint32_t stop = place_of(end);

    if (stop != arc.start) {
        arc.length = (stop - arc.start) & PLACE_MASK;
    }

    return arc;
}

static void draw_arc(GfxSurface *surface, const GfxRect *clip, GfxRect box, const Arc *arc,
                     const GfxShapeStyle *style)
{
    int32_t width = box.right - box.left;
    int32_t height = box.bottom - box.top;
    GfxCorner corner;

    gfx_corner_begin(&corner, width, height, width, height);
    for (int32_t row = 0; 2 * row < height; row++) {
        gfx_corner_next(&corner);
        for (int32_t column = corner.first; column <= corner.last; column++) {
            draw_arc_pixels(surface, clip, box, arc, row, column, style);
        }
    }
}

/* Whether a box has an outline that an arc can be part of. */
static bool has_outline(GfxRect box)
{
    return drawable(box) && box.right - box.left >= 2 && box.bottom - box.top >= 2;
}

void gfx_draw_arc(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);

    if (!has_outline(box) || style->pen_width == 0) {
        return;
    }

    Arc arc = arc_between(radial_pixel(box, start), radial_pixel(box, end));

    draw_arc(surface, clip, box, &arc, style);
}

/*
 * The pixels of a line in one row, as gfx_draw_line sets them but with both
 * ends in, or none. Its rows come in order, so each side of the row is found
 * by halving.
 */
static Span line_in_row(GfxPoint from, GfxPoint to, int32_t y)
{
    int32_t length = (int32_t) gfx_line_length(from.x, from.y, to.x, to.y);
    bool down = to.y >= from.y;
    int32_t bounds[2];
    GfxPoint at;

    if (down ? y < from.y || y > to.y : y > from.y || y < to.y) {
        return (Span) {0, -1};
    }
    /* The first pixel in the row, and the first past it. */
    for (int32_t past = 0; past < 2; past++) {
        int32_t low = 0;
        int32_t high = length + 1;

        while (low < high) {
            int32_t middle = low + (high - low) / 2;

            gfx_line_point(from.x, from.y, to.x, to.y, (uint32_t) middle, &at.x, &at.y);
            if ((down ? at.y - y : y - at.y) >= past) {
                high = middle;
            } else {
                low = middle + 1;
            }
        }
        bounds[past] = low;
    }

    Span span;

    gfx_line_point(from.x, from.y, to.x, to.y, (uint32_t) bounds[0], &span.left, &at.y);
    gfx_line_point(from.x, from.y, to.x, to.y, (uint32_t) bounds[1] - 1U, &span.right, &at.y);
    if (span.left > span.right) {
        span = (Span) {span.right, span.left};
    }

    return span;
}

/* A slice: its box, the two pixels of the outline it is cut to, and the arc between them. */
typedef struct Slice
{
    GfxRect box;
    GfxPoint centre;
    GfxPoint from;
    GfxPoint to;
    Arc arc;
} Slice;

/* A slice in one row, between the ellipse's two sides. */
typedef struct SliceRow
{
    /* From one side's outermost pixel to the other's, and what is between the sides. */
    Span whole;
    Span inside;
    /* Whether the arc has a side's outermost pixel, and its innermost: left, right. */
    bool outer[2];
    bool inner[2];
    /* The radial lines, the left one first, and the last column of either. */
    Span lines[2];
    int32_t end;
    bool has_line;
    /* What lies between the two lines is the slice's, not the gap's. */
    bool between;
} SliceRow;

static SliceRow slice_row(const Slice *slice, const GfxCorner *corner, int32_t row, bool upper)
{
    const GfxRect *box = &slice->box;
    int32_t y = upper ? box->top + row : box->bottom - 1 - row;
    Span from = line_in_row(slice->centre, slice->from, y);
    Span to = line_in_row(slice->centre, slice->to, y);
    bool has_from = from.left <= from.right;
    bool has_to = to.left <= to.right;
    SliceRow out = {
        .whole = {box->left + corner->first, box->right - 1 - corner->first},
        .inside = {box->left + corner->last + 1, box->right - 2 - corner->last},
        .lines = {has_from ? from : to, has_to ? to : from},
        .has_line = has_from || has_to,
        /* Counterclockwise from the first line: below the centre that is to its right. */
        .between = y > slice->centre.y};

    if (out.lines[1].left < out.lines[0].left) {
        Span first = out.lines[1];

        out.lines[1] = out.lines[0];
        out.lines[0] = first;
        out.between = !out.between;
    }
    out.end = out.lines[1].right > out.lines[0].right ? out.lines[1].right : out.lines[0].right;
    for (uint32_t side = 0; side < 2U; side++) {
        out.outer[side] = on_arc(&slice->arc, outline_place(side != 0, upper, row, corner->first));
        out.inner[side] = on_arc(&slice->arc, outline_place(side != 0, upper, row, corner->last));
    }

    return out;
}

/*
 * What a slice's outline closes in: up to three pieces, between the
 * ellipse's sides and the radial lines. Those at the sides are the slice's
 * where the arc is.
 */
static void brush_slice_row(GfxSurface *surface, const GfxRect *clip, int32_t y,
                            const SliceRow *row, const GfxShapeStyle *style)
{
    int32_t left = row->inside.left;
    int32_t right = row->inside.right;

    if (!row->has_line) {
        if (row->inner[0]) {
            brush_run(surface, clip, left, right, y, style);
        }
        return;
    }
    if (row->inner[0]) {
        brush_run(surface, clip, left, row->lines[0].left - 1, y, style);
    }
    if (row->between) {
        brush_run(surface, clip, row->lines[0].right + 1, row->lines[1].left - 1, y, style);
    }
    if (row->inner[1]) {
        brush_run(surface, clip, row->end + 1 > left ? row->end + 1 : left, right, y, style);
    }
}

/*
 * With no pen the outline is the brush's too, but for the last pixel of each
 * run, as in every shape that is only filled (PROVISIONAL: one slice was
 * measured, Q119GDI nopen).
 */
static void fill_slice_row(GfxSurface *surface, const GfxRect *clip, int32_t y, const SliceRow *row,
                           const GfxShapeStyle *style)
{
    int32_t start = row->outer[0] ? row->whole.left : row->lines[0].left;
    int32_t stop = row->has_line ? row->end : row->whole.right;

    if (!row->has_line && !row->outer[0]) {
        return;
    }
    if (row->has_line && !row->between && row->lines[0].right + 1 < row->lines[1].left) {
        brush_run(surface, clip, start, row->lines[0].right - 1, y, style);
        start = row->lines[1].left;
    }
    if (row->has_line && row->outer[1]) {
        stop = row->whole.right;
    }
    brush_run(surface, clip, start, stop - 1, y, style);
}

/* The lowest row of a slice, which one that is only filled leaves out. */
static int32_t lowest_row(const Slice *slice)
{
    int32_t lowest = slice->from.y > slice->to.y ? slice->from.y : slice->to.y;

    if (on_arc(&slice->arc, 3U << PLACE_QUARTER_BITS)) {
        return slice->box.bottom - 1;
    }

    return lowest > slice->centre.y ? lowest : slice->centre.y;
}

static void brush_slice(GfxSurface *surface, const GfxRect *clip, const Slice *slice,
                        const GfxShapeStyle *style)
{
    int32_t width = slice->box.right - slice->box.left;
    int32_t height = slice->box.bottom - slice->box.top;
    int32_t lowest = lowest_row(slice);
    GfxCorner corner;

    gfx_corner_begin(&corner, width, height, width, height);
    for (int32_t row = 0; 2 * row < height; row++) {
        gfx_corner_next(&corner);
        /* The middle row, where there is one, is the upper half's. */
        for (uint32_t half = 0; half < (2 * row == height - 1 ? 1U : 2U); half++) {
            bool upper = half == 0;
            int32_t y = upper ? slice->box.top + row : slice->box.bottom - 1 - row;
            SliceRow pieces = slice_row(slice, &corner, row, upper);

            if (style->pen_width != 0) {
                brush_slice_row(surface, clip, y, &pieces, style);
            } else if (y < lowest) {
                fill_slice_row(surface, clip, y, &pieces, style);
            }
        }
    }
}

/* Half of a sum, rounded down where a division would round toward 0. */
static int32_t half_down(int32_t sum)
{
    return sum >= 0 ? sum / 2 : -((1 - sum) / 2);
}

void gfx_draw_pie(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);

    if (!has_outline(box)) {
        return;
    }

    OutlinePixel first = radial_pixel(box, start);
    OutlinePixel last = radial_pixel(box, end);
    Slice slice = {box,
                   {half_down(box.left + box.right - 1), half_down(box.top + box.bottom - 1)},
                   point_of(box, first),
                   point_of(box, last),
                   arc_between(first, last)};

    if (style->has_brush) {
        brush_slice(surface, clip, &slice, style);
    }
    if (style->pen_width == 0) {
        return;
    }
    draw_arc(surface, clip, box, &slice.arc, style);
    for (uint32_t side = 0; side < 2U; side++) {
        GfxPoint to = side == 0 ? slice.from : slice.to;

        if (style->pen_width == 1) {
            gfx_draw_line(surface, clip, slice.centre.x, slice.centre.y, to.x, to.y, style->pen,
                          style->mix);
            put_run(surface, clip, to.x, to.x, to.y, style->pen, style->mix);
        } else {
            gfx_draw_wide_line(surface, clip, slice.centre.x, slice.centre.y, to.x, to.y,
                               style->pen_width, style->pen, style->mix);
        }
    }
}

/*
 * A Bezier as Windows 95 flattens one, which fits all twelve of run 12's
 * curves to the pixel (Q100GDI b_tiny to b_cusp; the lines joining the
 * pieces take the steep tie above): halved until both of its bends are at
 * most a pixel, its pieces' ends rounded to nearest, halves up. The halving
 * is exact: a piece at depth d keeps its points times 8 to the d.
 */
#define BEZIER_DEPTH_MAX 8U

typedef struct
{
    int64_t x;
    int64_t y;
} ExactPoint;

typedef struct
{
    GfxPoint *points;
    uint32_t count;
    uint32_t capacity;
} PointList;

static int64_t abs_i64(int64_t value)
{
    return value < 0 ? -value : value;
}

/* |a - 2b + c|, a piece's bend at b. */
static int64_t bend(int64_t a, int64_t b, int64_t c)
{
    return abs_i64(a - (b + b) + c);
}

static void bezier_halve(PointList *out, const ExactPoint p[4], uint32_t depth)
{
    uint32_t shift = 3U * depth;
    int64_t unit = (int64_t) 1 << shift;
    bool flat = bend(p[0].x, p[1].x, p[2].x) + bend(p[0].y, p[1].y, p[2].y) <= unit &&
                bend(p[1].x, p[2].x, p[3].x) + bend(p[1].y, p[2].y, p[3].y) <= unit;

    if (flat || depth == BEZIER_DEPTH_MAX) {
        if (out->count < out->capacity) {
            int64_t half = unit >> 1;

            out->points[out->count++] = (GfxPoint) {(int32_t) ((p[3].x + half) >> shift),
                                                    (int32_t) ((p[3].y + half) >> shift)};
        }
        return;
    }

    int64_t x01 = p[0].x + p[1].x;
    int64_t y01 = p[0].y + p[1].y;
    int64_t x12 = p[1].x + p[2].x;
    int64_t y12 = p[1].y + p[2].y;
    int64_t x23 = p[2].x + p[3].x;
    int64_t y23 = p[2].y + p[3].y;
    ExactPoint middle = {x01 + x12 + x12 + x23, y01 + y12 + y12 + y23};
    ExactPoint first[4] = {
        {p[0].x * 8, p[0].y * 8},
        {x01 * 4, y01 * 4},
        {(x01 + x12) * 2, (y01 + y12) * 2},
        middle,
    };
    ExactPoint second[4] = {
        middle,
        {(x12 + x23) * 2, (y12 + y23) * 2},
        {x23 * 4, y23 * 4},
        {p[3].x * 8, p[3].y * 8},
    };

    bezier_halve(out, first, depth + 1U);
    bezier_halve(out, second, depth + 1U);
}

uint32_t gfx_bezier_points(const GfxPoint curve[4], GfxPoint *points, uint32_t capacity)
{
    PointList out = {points, 0, capacity};
    ExactPoint exact[4];

    for (uint32_t corner = 0; corner < 4; corner++) {
        exact[corner] = (ExactPoint) {curve[corner].x, curve[corner].y};
    }
    bezier_halve(&out, exact, 0);

    return out.count;
}
