/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "draw.h"
#include "font.h"
#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_edge.h"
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

typedef enum
{
    ShapeEdge,
    ShapeFrameControl
} shape_kind_t;

/*
 * DrawEdge and DrawFrameControl: the figure drawn into every visible piece of
 * the DC's window, in screen coordinates, and the rectangle as the drawing
 * moved it written back in the DC's coordinates.
 */
static BOOL draw_shape(shape_kind_t kind, DWORD hdc, RECT *lprc, uint32_t first, uint32_t second)
{
    GuiCall call;
    BOOL drawn = FALSE;
    RECT rect;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = user32_surface();
    GuiRegion visible;

    if (dc != NULL && process_copy_in(&rect, lprc, sizeof(rect))) {
        RECT screen = {dc->origin_x + rect.left, dc->origin_y + rect.top, dc->origin_x + rect.right,
                       dc->origin_y + rect.bottom};
        RECT moved = screen;
        bool shown =
            surface != NULL && user32_dc_visible(dc, dc->clip, &visible) && visible.count != 0;

        if (shown) {
            user32_draw_begin(&visible);
        }
        /* With nothing visible the figure is still worked out, for its answer and rectangle. */
        for (uint32_t index = 0; index < (shown ? visible.count : 1); index++) {
            GfxSurface *target = shown ? surface : NULL;
            RECT piece = shown ? visible.rects[index] : screen;
            GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

            moved = screen;
            drawn = kind == ShapeEdge
                        ? gui_edge_draw(target, &limit, &moved, first, second)
                        : gui_edge_frame_control(target, &limit, &moved, first, second);
        }
        if (shown) {
            user32_draw_end();
        }

        if (moved.left != screen.left || moved.top != screen.top || moved.right != screen.right ||
            moved.bottom != screen.bottom) {
            RECT back = {moved.left - dc->origin_x, moved.top - dc->origin_y,
                         moved.right - dc->origin_x, moved.bottom - dc->origin_y};

            (void) process_copy_out(lprc, &back, sizeof(back));
        }
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI u32_DrawEdge(DWORD hdc, RECT *qrc, DWORD edge, DWORD grfFlags)
{
    return draw_shape(ShapeEdge, hdc, qrc, edge, grfFlags);
}

BOOL WINAPI u32_DrawFrameControl(DWORD hdc, RECT *lprc, DWORD uType, DWORD uState)
{
    return draw_shape(ShapeFrameControl, hdc, lprc, uType, uState);
}

/* The most of a string, and of a list of stops, TabbedTextOutA takes (PROVISIONAL). */
#define TABBED_TEXT_LIMIT 1024U
#define TABBED_STOP_LIMIT 64U
#define TABBED_DEFAULT_CELLS 8
/* The height GetTextMetricsA gives the system font (Q06METR). */
#define TABBED_TEXT_HEIGHT 16

/* The next stop after @p position, measured from the origin. */
static LONG next_stop(LONG position, const LONG *stops, uint32_t count, LONG cell)
{
    LONG interval = TABBED_DEFAULT_CELLS * cell;

    if (count == 1 && stops[0] > 0) {
        interval = stops[0];
    } else if (count > 1) {
        for (uint32_t index = 0; index < count; index++) {
            if (stops[index] > position) {
                return stops[index];
            }
        }
    }

    return (position / interval + 1) * interval;
}

/*
 * The text is drawn a run at a time with TextOutA, each tab sending the next
 * run to the next stop. With no stops, one falls every eight characters;
 * with one, every that many pixels; with more, at each in turn, measured
 * from nTabOrigin, and past the last as if there were none (PROVISIONAL: not
 * measured). The answer is the extent: the width in the low word, the
 * font's height in the high.
 */
DWORD WINAPI u32_TabbedTextOutA(DWORD hDC, LONG X, LONG Y, const char *lpString, LONG nCount,
                                LONG nTabPositions, const LONG *lpnTabStopPositions,
                                LONG nTabOrigin)
{
    static char text[TABBED_TEXT_LIMIT];
    LONG stops[TABBED_STOP_LIMIT];
    uint32_t length = nCount < 0 ? 0 : (uint32_t) nCount;
    uint32_t count = nTabPositions < 0 ? 0 : (uint32_t) nTabPositions;
    LONG cell = (LONG) gfx_font_system()->width;
    LONG x = X;
    uint32_t start = 0;

    if (length > TABBED_TEXT_LIMIT) {
        length = TABBED_TEXT_LIMIT;
    }
    if (count > TABBED_STOP_LIMIT) {
        count = TABBED_STOP_LIMIT;
    }
    if (lpnTabStopPositions == NULL) {
        count = 0;
    }
    if (!process_copy_in(text, lpString, length) ||
        (count != 0 && !process_copy_in(stops, lpnTabStopPositions, count * sizeof(stops[0])))) {
        return 0;
    }

    for (uint32_t index = 0; index <= length; index++) {
        if (index != length && text[index] != '\t') {
            continue;
        }
        if (index > start &&
            g32_TextOutA(hDC, x, Y, lpString + start, (LONG) (index - start)) == FALSE) {
            return 0;
        }
        x += (LONG) (index - start) * cell;
        if (index != length) {
            x = nTabOrigin + next_stop(x - nTabOrigin, stops, count, cell);
        }
        start = index + 1;
    }

    return ((uint32_t) TABBED_TEXT_HEIGHT << 16) | ((uint32_t) (x - X) & 0xFFFFU);
}
