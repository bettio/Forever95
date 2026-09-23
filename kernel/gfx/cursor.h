/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_CURSOR_H_
#define _GFX_CURSOR_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"
#include "surface.h"

/*
 * A pointer drawn in software over what is on the surface (ADR-084). It
 * keeps the pixels it covers and puts them back when it is hidden, so
 * nothing else has to know it is there, as long as whatever draws hides it
 * first where the two meet (documents/11 §11). It is not a compositor: the
 * surface holds the cursor's pixels while it is shown.
 */
#define GFX_CURSOR_WIDTH 13
#define GFX_CURSOR_HEIGHT 19

typedef struct GfxCursorShape
{
    /* Rows top down; 'B' black, 'W' white, anything else not drawn. */
    const char *rows[GFX_CURSOR_HEIGHT];
} GfxCursorShape;

typedef struct GfxCursor
{
    const GfxCursorShape *shape;
    bool shown;
    /* The top left of the shape, its hot spot, when it was shown. */
    int32_t x;
    int32_t y;
    /* The pixels under it, as the surface held them, row by row. */
    GfxRect saved_rect;
    uint32_t saved[GFX_CURSOR_WIDTH * GFX_CURSOR_HEIGHT];
} GfxCursor;

/**
 * @brief The arrow, the project's own drawing, with its hot spot at its tip
 */
const GfxCursorShape *gfx_cursor_arrow(void);

/**
 * @brief A hidden cursor of a shape
 */
void gfx_cursor_init(GfxCursor *cursor, const GfxCursorShape *shape);

/**
 * @brief Keep what is under the shape at x, y and draw it there
 *
 * Nothing happens if it is already shown.
 */
void gfx_cursor_show(GfxCursor *cursor, GfxSurface *surface, int32_t x, int32_t y);

/**
 * @brief Put back what the cursor covered
 *
 * Nothing happens if it is not shown.
 */
void gfx_cursor_hide(GfxCursor *cursor, GfxSurface *surface);

/**
 * @brief Whether the cursor is shown over any of a rectangle
 */
bool gfx_cursor_covers(const GfxCursor *cursor, GfxRect rect);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_CURSOR_H_ */
