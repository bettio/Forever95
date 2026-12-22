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
#include "icon.h"
#include "surface.h"

/*
 * A pointer drawn in software over what is on the surface (ADR-084,
 * ADR-150). It keeps the pixels it covers and puts them back when it is
 * hidden, so nothing else has to know it is there, as long as whatever draws
 * hides it first where the two meet (documents/11 §11). It is not a
 * compositor: the surface holds the cursor's pixels while it is shown. Its
 * shape is a cursor's picture, drawn as Windows 95 draws one: the mask ANDed
 * and the image XORed, so a pixel set in both inverts what is under it.
 */
#define GFX_CURSOR_SIDE 32

typedef struct GfxCursor
{
    const GfxIconImage *image;
    /* The part of the picture that changes what is under it, worked out as the picture is set. */
    GfxRect drawn;
    bool shown;
    /* The pointer, where the picture's hot spot was, when it was shown. */
    int32_t x;
    int32_t y;
    /* The pixels under it, as the surface held them, row by row. */
    GfxRect saved_rect;
    uint32_t saved[GFX_CURSOR_SIDE * GFX_CURSOR_SIDE];
} GfxCursor;

/**
 * @brief A hidden cursor of a picture
 */
void gfx_cursor_init(GfxCursor *cursor, const GfxIconImage *image);

/**
 * @brief Another picture, for the next time it is shown
 *
 * Only while it is hidden: a shown cursor keeps the shape it was drawn in.
 */
void gfx_cursor_set(GfxCursor *cursor, const GfxIconImage *image);

/**
 * @brief Keep what is under the picture with its hot spot at x, y and draw it
 * there
 *
 * Nothing happens if it is already shown. A picture bigger than
 * GFX_CURSOR_SIDE is cut to it.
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
