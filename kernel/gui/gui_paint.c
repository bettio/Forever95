/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_paint.h"

#include <stddef.h>

#include "draw.h"
#include "font.h"
#include "gui_frame.h"
#include "libk.h"
#include "text.h"

/*
 * GetSysColor 0 to 24 on the reference machine (Q06METR), turned from
 * Windows' 0x00BBGGRR into the renderer's 0x00RRGGBB.
 */
static const GfxColor system_colors[GUI_SYSTEM_COLORS] = {
    GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0x00, 0x80, 0x80), GFX_RGB(0x00, 0x00, 0x80),
    GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0x00, 0x00, 0x00),
    GFX_RGB(0xFF, 0xFF, 0xFF), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xC0, 0xC0, 0xC0),
    GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0x00, 0x00, 0x80), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0x80, 0x80, 0x80), GFX_RGB(0x80, 0x80, 0x80),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0xFF, 0xFF, 0xFF),
    GFX_RGB(0x00, 0x00, 0x00), GFX_RGB(0xC0, 0xC0, 0xC0), GFX_RGB(0x00, 0x00, 0x00),
    GFX_RGB(0xFF, 0xFF, 0xE1),
};

GfxColor gui_system_color(uint32_t index)
{
    return index < GUI_SYSTEM_COLORS ? system_colors[index] : GFX_RGB(0, 0, 0);
}

bool gui_brush_color(uint32_t brush, GfxColor *color_out)
{
    if (brush == 0 || brush > GUI_SYSTEM_COLORS) {
        return false;
    }

    *color_out = gui_system_color(brush - 1);

    return true;
}

static GfxRect to_gfx(RECT rect)
{
    return gfx_rect(rect.left, rect.top, rect.right, rect.bottom);
}

static RECT screen_of(const GfxSurface *surface)
{
    RECT screen = {0, 0, (int32_t) surface->width, (int32_t) surface->height};

    return screen;
}

void gui_paint_fill(GfxSurface *surface, const GuiRegion *clip, RECT rect, GfxColor color)
{
    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = to_gfx(clip->rects[index]);

        gfx_fill_rect(surface, &limit, to_gfx(rect), color);
    }
}

void gui_paint_text(GfxSurface *surface, const GuiRegion *clip, int32_t x, int32_t y,
                    const char *text, uint32_t length, GfxColor foreground,
                    const GfxColor *background)
{
    for (uint32_t index = 0; index < clip->count; index++) {
        GfxRect limit = to_gfx(clip->rects[index]);

        gfx_draw_text(surface, &limit, x, y, gfx_font_system(), text, length, foreground,
                      background);
    }
}

void gui_paint_desktop(GfxSurface *surface, const GuiRegion *area)
{
    GuiRegion visible = *area;

    gui_region_intersect(&visible, screen_of(surface));
    gui_paint_fill(surface, &visible, screen_of(surface), gui_system_color(GUI_COLOR_BACKGROUND));
}

static int32_t frame_width(const GuiWindow *window)
{
    RECT client = gui_frame_client(window->style, window->window);

    return client.left - window->window.left;
}

/* A raised edge: light on the top and left, dark on the bottom and right. */
static void raised_edge(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor light,
                        GfxColor dark)
{
    gfx_draw_hline(surface, clip, rect.left, rect.right - 1, rect.top, light);
    gfx_draw_vline(surface, clip, rect.left, rect.top, rect.bottom - 1, light);
    gfx_draw_hline(surface, clip, rect.left, rect.right, rect.bottom - 1, dark);
    gfx_draw_vline(surface, clip, rect.right - 1, rect.top, rect.bottom, dark);
}

static RECT caption_rect(const GuiWindow *window)
{
    int32_t frame = frame_width(window);
    RECT caption = {
        window->window.left + frame,
        window->window.top + frame,
        window->window.right - frame,
        window->window.top + frame + GUI_CAPTION_BAR,
    };

    return caption;
}

static void caption_in(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                       RECT limit)
{
    RECT clip = gui_rect_intersect(limit, window->window);
    RECT caption = caption_rect(window);
    GfxColor bar = gui_system_color(active ? GUI_COLOR_ACTIVECAPTION : GUI_COLOR_INACTIVECAPTION);
    GfxColor ink = gui_system_color(active ? GUI_COLOR_CAPTIONTEXT : GUI_COLOR_INACTIVECAPTIONTEXT);
    const GfxFont *font = gfx_font_system();
    int32_t text_top = caption.top + (GUI_CAPTION_BAR - (int32_t) font->height) / 2;
    GfxRect bar_limit = to_gfx(clip);
    GfxRect text_limit = to_gfx(gui_rect_intersect(clip, caption));

    gfx_fill_rect(surface, &bar_limit, to_gfx(caption), bar);
    gfx_draw_text(surface, &text_limit, caption.left + GUI_CAPTION_TEXT_LEFT, text_top, font, title,
                  (uint32_t) strlen(title), ink, NULL);
}

void gui_paint_caption(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                       const GuiRegion *visible)
{
    if ((window->style & WS_CAPTION) != WS_CAPTION) {
        return;
    }

    for (uint32_t index = 0; index < visible->count; index++) {
        caption_in(surface, window, title, active,
                   gui_rect_intersect(visible->rects[index], screen_of(surface)));
    }
}

/*
 * A sizing or dialog frame is two raised edges, Windows 95's window edge,
 * with button face inside them; a thin border is one line of the window
 * frame colour.
 */
static void frame_in(GfxSurface *surface, const GuiWindow *window, RECT clip)
{
    GfxRect limit = to_gfx(clip);
    GfxRect outer = to_gfx(window->window);
    RECT client = gui_frame_client(window->style, window->window);
    int32_t frame = frame_width(window);

    if (frame >= 2) {
        GfxRect inner = gfx_rect(outer.left + 1, outer.top + 1, outer.right - 1, outer.bottom - 1);
        RECT above_client = {window->window.left, window->window.top, window->window.right,
                             client.top};
        RECT left_of_client = {window->window.left, client.top, client.left, client.bottom};
        RECT right_of_client = {client.right, client.top, window->window.right, client.bottom};
        RECT below_client = {window->window.left, client.bottom, window->window.right,
                             window->window.bottom};
        GfxColor face = gui_system_color(GUI_COLOR_BTNFACE);

        gfx_fill_rect(surface, &limit, to_gfx(above_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(left_of_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(right_of_client), face);
        gfx_fill_rect(surface, &limit, to_gfx(below_client), face);
        raised_edge(surface, &limit, outer, gui_system_color(GUI_COLOR_3DLIGHT),
                    gui_system_color(GUI_COLOR_3DDKSHADOW));
        raised_edge(surface, &limit, inner, gui_system_color(GUI_COLOR_BTNHIGHLIGHT),
                    gui_system_color(GUI_COLOR_BTNSHADOW));
    } else if (frame == 1) {
        gfx_frame_rect(surface, &limit, outer, gui_system_color(GUI_COLOR_WINDOWFRAME));
    }
}

void gui_paint_frame(GfxSurface *surface, const GuiWindow *window, const char *title, bool active,
                     const GuiRegion *visible)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT clip = gui_rect_intersect(
            gui_rect_intersect(visible->rects[index], screen_of(surface)), window->window);

        frame_in(surface, window, clip);
    }

    gui_paint_caption(surface, window, title, active, visible);
}
