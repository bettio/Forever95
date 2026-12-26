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
 * reach on Windows 95, and the largest whose ellipse has products of 64 bits.
 */
#define GFX_SHAPE_MAX_EXTENT 32767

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
     * plain write. Every pixel is written once, but under a wide pen's
     * slanted line or ellipse, which are swept with overlapping squares
     * (PROVISIONAL with any mix but a plain write).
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
 * or taller than the box (PROVISIONAL).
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
 * point; the outline's pixels from the first, which is in, to the second,
 * which is not, are drawn with the pen. Radials that coincide draw the
 * whole outline (PROVISIONAL: U11's arc, the upper half of its ellipse less
 * the end radial's pixel, is the only one seen).
 */
void gfx_draw_arc(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxPoint start,
                  GfxPoint end, const GfxShapeStyle *style);

/**
 * @brief How far one row of an ellipse starts in from its box
 *
 * Row @p row of a @p width by @p height box spans left + inset to
 * right - 1 - inset. The box must be at least 2 by 2 and at most
 * GFX_SHAPE_MAX_EXTENT either way.
 */
int32_t gfx_ellipse_inset(int32_t width, int32_t height, int32_t row);

#ifdef __cplusplus
}
#endif

#endif /* _SHAPE_H_ */
