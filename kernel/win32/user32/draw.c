/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "draw.h"
#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_paint.h"
#include "process.h"
#include "user32_internal.h"

bool user32_brush_color(uint32_t brush, GfxColor *color_out)
{
    GuiGdiObject object;

    if (gui_brush_color(brush, color_out)) {
        return true;
    }
    if (!gui_gdi_find(&user32_desktop()->gdi, brush, &object) || object.kind != GuiGdiBrush ||
        !object.visible) {
        return false;
    }

    *color_out = object.color;

    return true;
}

/* Every piece of what is visible of the DC's window, in screen coordinates, filled. */
static void fill_screen(const GuiDc *dc, RECT area, GfxColor color)
{
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (surface == NULL || !user32_dc_visible(dc, dc->clip, &visible)) {
        return;
    }

    user32_draw_begin(&visible);
    for (uint32_t index = 0; index < visible.count; index++) {
        RECT piece = visible.rects[index];
        GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

        gfx_fill_rect(surface, &limit, gfx_rect(area.left, area.top, area.right, area.bottom),
                      color);
    }
    user32_draw_end();
}

/*
 * The brush is a handle or a system colour index plus one. A NULL brush
 * fills with the DC's own, as Windows 95 painted it white with a new DC's
 * (Q19DRAW, PROVISIONAL). Windows 95's answers are nonzero numbers of no
 * evident meaning; this one is 1.
 */
LONG WINAPI u32_FillRect(DWORD hDC, const RECT *lprc, DWORD hbr)
{
    GuiCall call;
    LONG filled = 0;
    RECT rect;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hDC);

    if (dc != NULL && process_copy_in(&rect, lprc, sizeof(rect))) {
        GfxColor color;

        if (user32_brush_color(hbr != 0 ? hbr : dc->brush, &color)) {
            RECT area = {dc->origin_x + rect.left, dc->origin_y + rect.top,
                         dc->origin_x + rect.right, dc->origin_y + rect.bottom};

            fill_screen(dc, area, color);
        }
        filled = 1;
    }

    gui_gateway_leave(&call);

    return filled;
}
