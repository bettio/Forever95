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

/* A rectangle or ellipse wider or taller than this is not drawn (PROVISIONAL). */
#define GFX_SHAPE_MAX_EXTENT 4096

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
