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

static bool drawable(GfxRect rect)
{
    return rect.right - rect.left <= GFX_SHAPE_MAX_EXTENT &&
           rect.bottom - rect.top <= GFX_SHAPE_MAX_EXTENT;
}

void gfx_draw_rectangle(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                        const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);

    if (!drawable(box)) {
        return;
    }

    /* Without a pen the brush stops one short on the right and at the bottom (r_fill). */
    if (style->pen_width == 0) {
        if (style->has_brush) {
            brush_rect(surface, clip, gfx_rect(box.left, box.top, box.right - 1, box.bottom - 1),
                       style);
        }
        return;
    }

    /* A one-pixel box has no outline to draw and no inside (r_1). */
    if (style->pen_width == 1 && (box.right - box.left < 2 || box.bottom - box.top < 2)) {
        return;
    }

    /* Each edge is centred on left, top, right - 1 and bottom - 1 (r_w2..r_w4). */
    int32_t before = (int32_t) (style->pen_width / 2);
    int32_t after = (int32_t) ((style->pen_width - 1) / 2);
    int32_t left = box.left;
    int32_t top = box.top;
    int32_t right = box.right - 1;
    int32_t bottom = box.bottom - 1;

    if (style->has_brush) {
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
 * Whether a half-width of `reach` (in half pixels) is within `slack`
 * eighths of a pixel of the ellipse at height `offset` (in half pixels), for
 * half-axes of width_span / 2 and height_span / 2 pixels:
 *     reach <= width_span * sqrt(height_span^2 - offset^2) / height_span + slack / 4
 * squared, in integers.
 */
static bool within(int32_t reach, int32_t slack, int32_t width_span, int32_t height_span,
                   int32_t offset)
{
    int32_t excess = 4 * reach - slack;

    if (excess <= 0) {
        return true;
    }

    uint64_t lhs =
        (uint64_t) excess * (uint64_t) excess * (uint64_t) height_span * (uint64_t) height_span;
    uint64_t rhs =
        16U * (uint64_t) width_span * (uint64_t) width_span *
        ((uint64_t) height_span * (uint64_t) height_span - (uint64_t) offset * (uint64_t) offset);

    return lhs <= rhs;
}

/*
 * PROVISIONAL (ADR-092): the fit closest to Q14GDI's ellipses. A row reaches
 * as far as the curve does half a row nearer the middle, plus an eighth, or
 * as far as the curve through the row itself rounds to, whichever is wider.
 * It matches every measured circle up to 11 pixels; 18x8, 8x18, 20x20 and
 * G03ELPS's 232x133 come out a pixel narrower on a few rows.
 */
int32_t gfx_ellipse_inset(int32_t width, int32_t height, int32_t row)
{
    int32_t width_span = width - 1;
    int32_t height_span = height - 1;
    int32_t offset = abs_i32(2 * row - height_span);
    int32_t inner = offset > 0 ? offset - 1 : 0;
    int32_t low = 0;
    int32_t high = width_span / 2;

    /* The smallest inset whose half-width still reaches the curve. */
    while (low < high) {
        int32_t middle = low + (high - low) / 2;
        int32_t reach = width_span - 2 * middle;

        if (within(reach, 1, width_span, height_span, inner) ||
            within(reach, 4, width_span, height_span, offset)) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }

    return low;
}

typedef struct Span
{
    int32_t left;
    int32_t right;
} Span;

/*
 * A row of a box whose corners are an ellipse of corner_width by
 * corner_height cut in four, its halves at the box's top and bottom: the
 * ellipse's own row there, the whole width between. An ellipse is the box
 * whose corner is the box itself.
 */
static Span rounded_row(GfxRect box, int32_t corner_width, int32_t corner_height, int32_t row)
{
    int32_t height = box.bottom - box.top;
    int32_t inset = 0;

    if (corner_width >= 2 && corner_height >= 2) {
        if (row < corner_height / 2) {
            inset = gfx_ellipse_inset(corner_width, corner_height, row);
        } else if (row >= height - (corner_height - corner_height / 2)) {
            inset = gfx_ellipse_inset(corner_width, corner_height, row - (height - corner_height));
        }
    }

    Span span = {box.left + inset, box.right - 1 - inset};

    return span;
}

typedef struct Rows
{
    int32_t first;
    /* One past the last. */
    int32_t end;
} Rows;

/* The rows of a box that a pen this wide can show in the clip: the others may be thousands. */
static Rows rows_in_sight(const GfxSurface *surface, const GfxRect *clip, GfxRect box,
                          uint32_t pen_width)
{
    GfxRect area = gfx_surface_bounds(surface);
    int32_t reach = (int32_t) pen_width;

    if (clip != NULL) {
        area = gfx_rect_intersect(area, *clip);
    }

    Rows rows = {max_i32(0, area.top - reach - box.top),
                 min_i32(box.bottom - box.top, area.bottom + reach - box.top)};

    return rows;
}

static void draw_rounded(GfxSurface *surface, const GfxRect *clip, GfxRect box,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style);

/* A row of an ellipse: the box whose corner is the box itself. */
static Span ellipse_row(GfxRect box, int32_t row)
{
    return rounded_row(box, box.right - box.left, box.bottom - box.top, row);
}

void gfx_draw_ellipse(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                      const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);

    draw_rounded(surface, clip, box, box.right - box.left, box.bottom - box.top, style);
}

/*
 * PROVISIONAL (ADR-250): the ellipse's rules with the corner ellipse in
 * place of the whole box, which is no wider or taller than the box; one
 * RoundRect of Q52BMP2 (rrect_h) is the only one Windows 95 was seen to draw.
 */
void gfx_draw_round_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);
    int32_t width = box.right - box.left;
    int32_t height = box.bottom - box.top;

    corner_width = abs_i32(corner_width);
    corner_height = abs_i32(corner_height);
    draw_rounded(surface, clip, box, corner_width < width ? corner_width : width,
                 corner_height < height ? corner_height : height, style);
}

static void draw_rounded(GfxSurface *surface, const GfxRect *clip, GfxRect box,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style)
{
    int32_t height = box.bottom - box.top;

    /* A box under 2 by 2 draws nothing (e_1). */
    if (!drawable(box) || box.right - box.left < 2 || height < 2) {
        return;
    }

    Rows rows = rows_in_sight(surface, clip, box, style->pen_width);

    /* Without a pen the brush fills the rows but the last, each one short (e_fill). */
    if (style->pen_width == 0) {
        if (style->has_brush) {
            for (int32_t row = rows.first; row < min_i32(rows.end, height - 1); row++) {
                Span span = rounded_row(box, corner_width, corner_height, row);

                brush_run(surface, clip, span.left, span.right - 1, box.top + row, style);
            }
        }
        return;
    }

    /*
     * The outline is every pixel of the rows' spans with a neighbour outside
     * them, above, below or beside; the brush has the rest (e_10, e_gray).
     */
    for (int32_t row = rows.first; row < rows.end; row++) {
        Span span = rounded_row(box, corner_width, corner_height, row);
        int32_t y = box.top + row;
        int32_t inside_left = span.right + 1;
        int32_t inside_right = span.right;

        if (row > 0 && row < height - 1) {
            Span above = rounded_row(box, corner_width, corner_height, row - 1);
            Span below = rounded_row(box, corner_width, corner_height, row + 1);

            inside_left = max_i32(span.left + 1, max_i32(above.left, below.left));
            inside_right = min_i32(span.right - 1, min_i32(above.right, below.right));
        }

        if (inside_left > inside_right) {
            inside_left = span.right + 1;
            inside_right = span.right;
        } else if (style->has_brush) {
            brush_run(surface, clip, inside_left, inside_right, y, style);
        }

        for (int32_t x = span.left; x <= span.right; x++) {
            if (x >= inside_left && x <= inside_right) {
                x = inside_right;
                continue;
            }
            if (style->pen_width == 1) {
                put_run(surface, clip, x, x, y, style->pen, style->mix);
            } else {
                /* PROVISIONAL: a wide pen is swept along the one-pixel outline. */
                pen_square(surface, clip, x, y, style->pen_width, style->pen, style->mix);
            }
        }
    }
}

/*
 * The column where an edge meets the top of row @p y, to the nearest,
 * halves up. An edge that crosses more columns than rows is met 3/16 of a
 * row lower: any part from there to 1/5 draws all of Windows 95's polygons
 * that have such an edge, and why it does is not known (PROVISIONAL:
 * Q100GSHP, Q113GDI). Coordinates are 16 bits wide, as Windows 95's GDI has
 * them.
 */
static int32_t edge_column(GfxPoint top, GfxPoint bottom, int32_t y)
{
    bool leftwards = bottom.x < top.x;
    uint32_t across = (uint32_t) (leftwards ? top.x - bottom.x : bottom.x - top.x);
    uint32_t down = (uint32_t) (bottom.y - top.y);
    uint32_t walked = across * (uint32_t) (y - top.y);
    /* What is left of a column, in sixteenths of a row's share of the edge. */
    uint32_t rest = 16U * (walked % down) + (across > down ? 3U * across : 0U);
    uint32_t columns = walked / down + rest / (16U * down);

    rest %= 16U * down;
    if (leftwards) {
        return top.x - (int32_t) (columns + (rest > 8U * down ? 1U : 0U));
    }

    return top.x + (int32_t) (columns + (rest >= 8U * down ? 1U : 0U));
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

static void fill_polygon(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                         uint32_t count, const GfxShapeStyle *style)
{
    PolygonFill fill = {surface, clip, style};

    gfx_polygon_runs(points, count, style->winding, fill_run, &fill);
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

void gfx_draw_polygon(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                      uint32_t count, const GfxShapeStyle *style)
{
    if (count < 2U || count > GFX_POLYGON_MAX_POINTS) {
        return;
    }

    if (style->has_brush) {
        fill_polygon(surface, clip, points, count, style);
    }
    if (style->pen_width == 0) {
        return;
    }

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

/* Twice a point's place from the box's centre, upwards positive, as the radials are measured. */
static GfxPoint from_centre(GfxRect box, int32_t x, int32_t y)
{
    GfxPoint vector = {2 * x - (box.left + box.right - 1), (box.top + box.bottom - 1) - 2 * y};

    return vector;
}

static int64_t cross(GfxPoint a, GfxPoint b)
{
    return (int64_t) a.x * b.y - (int64_t) a.y * b.x;
}

static int64_t dot(GfxPoint a, GfxPoint b)
{
    return (int64_t) a.x * b.x + (int64_t) a.y * b.y;
}

/* Whether a vector lies from the start radial counterclockwise up to, not on, the end radial. */
static bool in_sweep(GfxPoint start, GfxPoint end, GfxPoint vector)
{
    int64_t turn = cross(start, end);
    int64_t from_start = cross(start, vector);
    int64_t to_end = cross(vector, end);
    bool on_start = from_start == 0 && dot(start, vector) > 0;

    if (turn == 0 && dot(start, end) > 0) {
        return true;
    }
    if (turn > 0) {
        return (from_start > 0 || on_start) && to_end > 0;
    }
    if (turn < 0) {
        return !(cross(end, vector) >= 0 && cross(vector, start) > 0) || on_start;
    }

    return from_start > 0 || on_start;
}

void gfx_draw_arc(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style)
{
    GfxRect box = normalised(rect);
    int32_t height = box.bottom - box.top;

    if (!drawable(box) || box.right - box.left < 2 || height < 2 || style->pen_width == 0) {
        return;
    }

    GfxPoint from = from_centre(box, start.x, start.y);
    GfxPoint to = from_centre(box, end.x, end.y);
    Rows rows = rows_in_sight(surface, clip, box, style->pen_width);

    /* The outline is gfx_draw_ellipse's, every pixel of a row's span with a neighbour outside. */
    for (int32_t row = rows.first; row < rows.end; row++) {
        Span span = ellipse_row(box, row);
        int32_t y = box.top + row;
        int32_t inside_left = span.right + 1;
        int32_t inside_right = span.right;

        if (row > 0 && row < height - 1) {
            Span above = ellipse_row(box, row - 1);
            Span below = ellipse_row(box, row + 1);

            inside_left = max_i32(span.left + 1, max_i32(above.left, below.left));
            inside_right = min_i32(span.right - 1, min_i32(above.right, below.right));
        }

        for (int32_t x = span.left; x <= span.right; x++) {
            if (x >= inside_left && x <= inside_right) {
                x = inside_right;
                continue;
            }
            if (!in_sweep(from, to, from_centre(box, x, y))) {
                continue;
            }
            if (style->pen_width == 1) {
                put_run(surface, clip, x, x, y, style->pen, style->mix);
            } else {
                pen_square(surface, clip, x, y, style->pen_width, style->pen, style->mix);
            }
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
