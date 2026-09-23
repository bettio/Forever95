/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cursor.h"

#include <stddef.h>

/*
 * Drawn for this project, not taken from any system's cursor resources.
 * clang-format would pack the rows into columns; one row a line is the
 * drawing.
 */
/* clang-format off */
static const GfxCursorShape arrow = {{
    "B............",
    "BB...........",
    "BWB..........",
    "BWWB.........",
    "BWWWB........",
    "BWWWWB.......",
    "BWWWWWB......",
    "BWWWWWWB.....",
    "BWWWWWWWB....",
    "BWWWWWWWWB...",
    "BWWWWWWWWWB..",
    "BWWWWWWWWWWB.",
    "BWWWWWWBBBBBB",
    "BWWWBWWB.....",
    "BWWB.BWWB....",
    "BWB..BWWB....",
    "BB....BWWB...",
    "B.....BWWB...",
    ".......BB....",
}};
/* clang-format on */

const GfxCursorShape *gfx_cursor_arrow(void)
{
    return &arrow;
}

void gfx_cursor_init(GfxCursor *cursor, const GfxCursorShape *shape)
{
    cursor->shape = shape;
    cursor->shown = false;
    cursor->x = 0;
    cursor->y = 0;
    cursor->saved_rect = gfx_rect(0, 0, 0, 0);
}

static GfxRect shape_rect(int32_t x, int32_t y)
{
    return gfx_rect(x, y, x + GFX_CURSOR_WIDTH, y + GFX_CURSOR_HEIGHT);
}

void gfx_cursor_show(GfxCursor *cursor, GfxSurface *surface, int32_t x, int32_t y)
{
    if (cursor->shown) {
        return;
    }

    GfxRect rect = gfx_rect_intersect(shape_rect(x, y), gfx_surface_bounds(surface));

    cursor->shown = true;
    cursor->x = x;
    cursor->y = y;
    cursor->saved_rect = rect;

    for (int32_t row = rect.top; row < rect.bottom; row++) {
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);
        const char *shape_row = cursor->shape->rows[row - y];

        for (int32_t column = rect.left; column < rect.right; column++) {
            char dot = shape_row[column - x];

            cursor->saved[(row - y) * GFX_CURSOR_WIDTH + (column - x)] = pixels[column];
            if (dot == 'B') {
                pixels[column] = gfx_surface_pack(surface, GFX_RGB(0, 0, 0));
            } else if (dot == 'W') {
                pixels[column] = gfx_surface_pack(surface, GFX_RGB(0xFF, 0xFF, 0xFF));
            }
        }
    }
}

void gfx_cursor_hide(GfxCursor *cursor, GfxSurface *surface)
{
    if (!cursor->shown) {
        return;
    }

    GfxRect rect = cursor->saved_rect;

    for (int32_t row = rect.top; row < rect.bottom; row++) {
        uint32_t *pixels = gfx_surface_row(surface, (uint32_t) row);

        for (int32_t column = rect.left; column < rect.right; column++) {
            pixels[column] =
                cursor->saved[(row - cursor->y) * GFX_CURSOR_WIDTH + (column - cursor->x)];
        }
    }

    cursor->shown = false;
}

bool gfx_cursor_covers(const GfxCursor *cursor, GfxRect rect)
{
    return cursor->shown && !gfx_rect_is_empty(gfx_rect_intersect(cursor->saved_rect, rect));
}
