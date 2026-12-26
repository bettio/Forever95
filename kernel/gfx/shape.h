/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHAPE_H_
#define _SHAPE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "bitmap.h"
#include "draw.h"
#include "surface.h"

/*
 * Lines, rectangles and ellipses with the pixels Windows 95's GDI gives them
 * (Q14GDI, ADR-092). Every coordinate is the surface's, and every write is
 * clipped like the solid primitives in draw.h.
 */

/*
 * A rectangle wider or taller than this has its edges and no fill (Q119ODD),
 * and an ellipse is not drawn (PROVISIONAL): as far as the SDK lets a box
 * reach on Windows 95. A wider pen is one as wide as this.
 */
#define GFX_SHAPE_MAX_EXTENT 32767

/*
 * The widest and tallest box a GfxCorner follows, which is enough for the
 * widest shape with the widest pen around it. The squares it works with would
 * pass 32 bits in one 92683 wide.
 */
#define GFX_CORNER_MAX_EXTENT 65535

/**
 * @brief Where a pen and a brush put their colour, or that one is absent
 */
typedef struct GfxShapeStyle
{
    /* 0 for no pen; 1 for a one-pixel pen; more for a wide one. */
    uint32_t pen_width;
    GfxColor pen;
    bool has_brush;
    GfxColor brush;
    /*
     * SetROP2's mix for the pen and the brush alike (gfx_mix_rect), 0 for a
     * plain write. Every pixel is written once, but where an ellipse's
     * one-pixel outline lies over its brush, as on Windows 95, and under a
     * wide pen's slanted line or arc, which are swept with overlapping
     * squares (PROVISIONAL with any mix but a plain write).
     */
    uint32_t mix;
    /* A hatched or patterned brush: its cell at each pixel, in place of the one colour. */
    const GfxBrush *pattern;
    /* A polygon filled by its winding number, as WINDING fills, rather than alternately. */
    bool winding;
} GfxShapeStyle;

/**
 * @brief A one-pixel line from (x0, y0) up to, but not including, (x1, y1)
 *
 * The pixels are the same whichever end the line is drawn from; a line of
 * no length draws nothing.
 */
void gfx_draw_line(GfxSurface *surface, const GfxRect *clip, int32_t x0, int32_t y0, int32_t x1,
                   int32_t y1, GfxColor color, uint32_t mix);

/**
 * @brief How many pixels gfx_draw_line lights for a line: one a step along
 *        its major axis, the end left out
 */
uint32_t gfx_line_length(int32_t x0, int32_t y0, int32_t x1, int32_t y1);

/**
 * @brief The pixel gfx_draw_line lights @p index steps from (x0, y0), going
 *        towards (x1, y1), as LineDDA hands them out (Q53GAME linedda)
 */
void gfx_line_point(int32_t x0, int32_t y0, int32_t x1, int32_t y1, uint32_t index, int32_t *x_out,
                    int32_t *y_out);

/**
 * @brief A line drawn with a pen @p width pixels wide, both ends included
 */
void gfx_draw_wide_line(GfxSurface *surface, const GfxRect *clip, int32_t x0, int32_t y0,
                        int32_t x1, int32_t y1, uint32_t width, GfxColor color, uint32_t mix);

/**
 * @brief Rectangle(left, top, right, bottom), normalised first
 */
void gfx_draw_rectangle(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                        const GfxShapeStyle *style);

/**
 * @brief Ellipse(left, top, right, bottom), normalised first
 */
void gfx_draw_ellipse(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                      const GfxShapeStyle *style);

/**
 * @brief RoundRect(left, top, right, bottom, width, height), normalised first
 *
 * The ellipse's rules, its corners an ellipse of width by height, no wider
 * or taller than the box; corners of no width or no height are Rectangle's
 * (PROVISIONAL).
 */
void gfx_draw_round_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect,
                         int32_t corner_width, int32_t corner_height, const GfxShapeStyle *style);

/* The most points a polygon or a line through points takes (PROVISIONAL). */
#define GFX_POLYGON_MAX_POINTS 1024U

typedef struct GfxPoint
{
    int32_t x;
    int32_t y;
} GfxPoint;

/**
 * @brief One Bezier curve as the ends of the lines that draw it, after its start
 *
 * Halved, de Casteljau's way and exactly, until both |P0 - 2P1 + P2| and
 * |P1 - 2P2 + P3|, as |dx| + |dy|, are at most a pixel; each piece's end
 * rounded to nearest, halves up.
 *
 * @return How many points were written, at most @p capacity
 */
uint32_t gfx_bezier_points(const GfxPoint curve[4], GfxPoint *points, uint32_t capacity);

/**
 * @brief Polygon: the points joined in order, the last back to the first
 *
 * Each edge is drawn as LineTo draws it, and the inside is filled
 * alternately: on each row, the pixels from one crossing of the edges with
 * the row's top to the next, taking the crossings in pairs, each rounded to
 * the nearest column (Q100GSHP's sixteen polygons, Q52BMP2's poly_h). With
 * the style's winding set, a pixel is filled where the edges crossed so
 * far, each downward one counting one and each upward one minus one, do not
 * sum to none. Fewer than two points or more than GFX_POLYGON_MAX_POINTS
 * draw nothing.
 */
void gfx_draw_polygon(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                      uint32_t count, const GfxShapeStyle *style);

/**
 * @brief PolyPolygon: several polygons filled as one shape, each with its count
 *        of the points, and each one's sides drawn
 *
 * One of fewer than two points, or more than GFX_POLYGON_MAX_POINTS in all,
 * draws nothing.
 */
void gfx_draw_polygons(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                       const uint32_t *counts, uint32_t polygons, const GfxShapeStyle *style);

/**
 * @brief The runs of pixels a polygon's inside fills, row by row from the
 *        top, each as @p emit hears it: its row and its first and last
 *        column, as gfx_draw_polygon fills them
 */
void gfx_polygon_runs(const GfxPoint *points, uint32_t count, bool winding,
                      void (*emit)(void *context, int32_t y, int32_t left, int32_t right),
                      void *context);

/**
 * @brief gfx_polygon_runs for several polygons filled as one shape, each
 *        with its count of the points, GFX_POLYGON_MAX_POINTS in all at most
 */
void gfx_polygons_runs(const GfxPoint *points, const uint32_t *counts, uint32_t polygons,
                       bool winding,
                       void (*emit)(void *context, int32_t y, int32_t left, int32_t right),
                       void *context);

/**
 * @brief Polyline: the points joined in order, not back to the first
 *
 * Each segment is drawn as LineTo draws it, so the last point is left out.
 * Fewer than two points or more than GFX_POLYGON_MAX_POINTS draw nothing.
 */
void gfx_draw_polyline(GfxSurface *surface, const GfxRect *clip, const GfxPoint *points,
                       uint32_t count, const GfxShapeStyle *style);

/**
 * @brief Arc: the ellipse's outline from one radial counterclockwise to another
 *
 * The radials run from the box's centre through the start and the end
 * point. Each meets the outline at one of its pixels; the pixels from the
 * first, which is in, to the second, which is not, are drawn with the pen.
 * Radials that meet the same pixel draw the whole outline.
 */
void gfx_draw_arc(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style);

/**
 * @brief Pie: gfx_draw_arc's part of the outline, a line from the box's
 *        centre to each end of it, and the brush in what they close in
 *
 * The centre is a pixel, the upper left one of the middle where that is two
 * or four. Both lines have both their ends (Q119GDI quarter, thin, same).
 */
void gfx_draw_pie(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style);

/**
 * @brief The upper left corner of an ellipse or of a box with round corners,
 *        row by row from the top; the other three are its mirrors
 *
 * One row of the outline has the columns from first to last, counted in
 * from the box's side: the outermost, and the one before the row above
 * starts. A shape with no outline, a brush's without a pen or a region's, is
 * one row and one column smaller, its last ones left out: a row of its upper
 * half starts at first, one of its lower half, as far from the bottom as
 * this is from the top, at last.
 */
typedef struct GfxCorner
{
    int32_t first;
    int32_t last;
    /* The ellipse's half-axes, and how far the walk is from its middle. */
    int32_t across;
    int32_t down;
    int32_t x;
    int32_t y;
    /* How far outside of the curve that is (gfx_corner_next). */
    int64_t outside;
} GfxCorner;

/**
 * @brief Start above the first row of a box
 *
 * @param width The box's own, GFX_CORNER_MAX_EXTENT at most, as @p height
 * @param corner_width The width of the ellipse whose quarters the corners
 *                     are, no wider than the box: the box's own for an
 *                     ellipse, none for square corners
 */
void gfx_corner_begin(GfxCorner *corner, int32_t width, int32_t height, int32_t corner_width,
                      int32_t corner_height);

/**
 * @brief Go down one row, no further than the box's middle
 */
void gfx_corner_next(GfxCorner *corner);

#ifdef __cplusplus
}
#endif

#endif /* _SHAPE_H_ */
