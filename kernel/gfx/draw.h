/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DRAW_H_
#define _DRAW_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "surface.h"

/*
 * Solid primitives on a surface. Each one clips before it writes anything,
 * against the caller's clip and the surface's own bounds, and then writes
 * whole row spans: nothing here draws a pixel at a time, and nothing ever
 * lands outside clip and surface, whatever coordinates come in.
 *
 * A rectangle includes its left and top edges and excludes its right and
 * bottom ones, as a Win32 RECT does, so its size is right - left by
 * bottom - top and an empty rectangle has nothing to draw.
 */

typedef struct
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} GfxRect;

static inline GfxRect gfx_rect(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    GfxRect rect = {left, top, right, bottom};

    return rect;
}

/**
 * @brief Whether a rectangle covers no pixel, which includes an inverted one
 */
bool gfx_rect_is_empty(GfxRect rect);

/**
 * @brief The pixels two rectangles share
 *
 * @return An empty rectangle when they share none
 */
GfxRect gfx_rect_intersect(GfxRect a, GfxRect b);

/**
 * @brief The whole surface as a rectangle
 */
GfxRect gfx_surface_bounds(const GfxSurface *surface);

/**
 * @brief Fill a rectangle with one colour
 *
 * @param clip Where drawing may land, or NULL for the whole surface
 */
void gfx_fill_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color);

/* SetROP2's mixes run from R2_BLACK, 1, to R2_WHITE, 16; R2_COPYPEN, 13, writes the colour. */
#define GFX_MIX_COPYPEN 13U

/**
 * @brief Mix a colour into a rectangle as SetROP2's @p mix does
 *
 * Each bit of the result is bit (2 * pen + destination) of mix - 1, the
 * pen's bit and the destination's taken from the same place, which is how
 * the sixteen mixes are numbered. 0 counts as R2_COPYPEN.
 *
 * @param clip Where drawing may land, or NULL for the whole surface
 */
void gfx_mix_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color,
                  uint32_t mix);

/**
 * @brief Draw pixels left to right - 1 of row y
 */
void gfx_draw_hline(GfxSurface *surface, const GfxRect *clip, int32_t left, int32_t right,
                    int32_t y, GfxColor color);

/**
 * @brief Draw pixels top to bottom - 1 of column x
 */
void gfx_draw_vline(GfxSurface *surface, const GfxRect *clip, int32_t x, int32_t top,
                    int32_t bottom, GfxColor color);

/**
 * @brief Draw the one-pixel border just inside a rectangle
 */
void gfx_frame_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor color);

/**
 * @brief Invert every other pixel of @p rect, those whose x + y + @p phase is even
 *
 * A halftone XOR, as a drag outline is drawn: drawn twice, it is gone. The
 * phase lets the pattern follow an origin other than the surface's.
 */
void gfx_invert_halftone(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t phase);

/*
 * A halftone pattern XORed in two colours: the pixels gfx_invert_halftone
 * would invert with @p on, the others with @p off.
 */
void gfx_xor_halftone(GfxSurface *surface, const GfxRect *clip, GfxRect rect, uint32_t phase,
                      GfxColor on, GfxColor off);

/**
 * @brief Invert every pixel of @p rect: drawn twice, it is gone
 */
void gfx_invert_rect(GfxSurface *surface, const GfxRect *clip, GfxRect rect);

/**
 * @brief Copy what is in @p source to the same rectangle moved by dx, dy
 *
 * The two may overlap. Only what lies on the surface at both ends is copied.
 */
void gfx_copy_rect(GfxSurface *surface, GfxRect source, int32_t dx, int32_t dy);

#ifdef __cplusplus
}
#endif

#endif /* _DRAW_H_ */
