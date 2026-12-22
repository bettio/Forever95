/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cursor.h"

#include <stddef.h>

#define WHITE GFX_RGB(0xFF, 0xFF, 0xFF)

static int32_t side(uint32_t size)
{
    return size < GFX_CURSOR_SIDE ? (int32_t) size : GFX_CURSOR_SIDE;
}

/*
 * The part of a picture that changes what is under it: past a pixel both
 * clear and black the surface is left as it is, so only this part is kept
 * and drawn, and a drawing elsewhere need not take the cursor off.
 */
static GfxRect drawn_box(const GfxIconImage *image)
{
    int32_t width = side(image->width);
    int32_t height = side(image->height);
    GfxRect box = gfx_rect(width, height, 0, 0);

    for (int32_t y = 0; y < height; y++) {
        for (int32_t x = 0; x < width; x++) {
            if (gfx_icon_masked(image, (uint32_t) x, (uint32_t) y) &&
                gfx_icon_xor(image, (uint32_t) x, (uint32_t) y) == 0) {
                continue;
            }
            box.left = x < box.left ? x : box.left;
            box.top = y < box.top ? y : box.top;
            box.right = x + 1 > box.right ? x + 1 : box.right;
            box.bottom = y + 1 > box.bottom ? y + 1 : box.bottom;
        }
    }

    return box.left < box.right ? box : gfx_rect(0, 0, 0, 0);
}

static void set_picture(GfxCursor *cursor, const GfxIconImage *image)
{
    cursor->image = image;
    cursor->drawn = image != NULL ? drawn_box(image) : gfx_rect(0, 0, 0, 0);
}

void gfx_cursor_init(GfxCursor *cursor, const GfxIconImage *image)
{
    set_picture(cursor, image);
    cursor->shown = false;
    cursor->x = 0;
    cursor->y = 0;
    cursor->saved_rect = gfx_rect(0, 0, 0, 0);
}

void gfx_cursor_set(GfxCursor *cursor, const GfxIconImage *image)
{
    if (!cursor->shown) {
        set_picture(cursor, image);
    }
}

/* Where the picture's top left goes for the pointer at x, y. */
static int32_t left_of(const GfxCursor *cursor)
{
    return cursor->x - cursor->image->hot_x;
}

static int32_t top_of(const GfxCursor *cursor)
{
    return cursor->y - cursor->image->hot_y;
}

void gfx_cursor_show(GfxCursor *cursor, GfxSurface *surface, int32_t x, int32_t y)
{
    if (cursor->shown || cursor->image == NULL) {
        return;
    }

    const GfxIconImage *image = cursor->image;

    cursor->shown = true;
    cursor->x = x;
    cursor->y = y;

    int32_t left = left_of(cursor);
    int32_t top = top_of(cursor);
    GfxRect drawn = cursor->drawn;
    GfxRect rect = gfx_rect_intersect(
        gfx_rect(left + drawn.left, top + drawn.top, left + drawn.right, top + drawn.bottom),
        gfx_surface_bounds(surface));

    cursor->saved_rect = rect;
    for (int32_t row = rect.top; row < rect.bottom; row++) {
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = rect.left; column < rect.right; column++) {
            uint32_t x_in = (uint32_t) (column - left);
            uint32_t y_in = (uint32_t) (row - top);
            GfxColor under = gfx_surface_unpack(surface, pixels[column]);
            GfxColor mask = gfx_icon_masked(image, x_in, y_in) ? WHITE : 0;

            cursor->saved[y_in * GFX_CURSOR_SIDE + x_in] = pixels[column];
            pixels[column] =
                gfx_surface_pack(surface, (under & mask) ^ gfx_icon_xor(image, x_in, y_in));
        }
    }
}

void gfx_cursor_hide(GfxCursor *cursor, GfxSurface *surface)
{
    if (!cursor->shown) {
        return;
    }

    GfxRect rect = cursor->saved_rect;
    int32_t left = left_of(cursor);
    int32_t top = top_of(cursor);

    for (int32_t row = rect.top; row < rect.bottom; row++) {
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = rect.left; column < rect.right; column++) {
            pixels[column] = cursor->saved[(row - top) * GFX_CURSOR_SIDE + (column - left)];
        }
    }

    cursor->shown = false;
}

bool gfx_cursor_covers(const GfxCursor *cursor, GfxRect rect)
{
    return cursor->shown && !gfx_rect_is_empty(gfx_rect_intersect(cursor->saved_rect, rect));
}
