/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1997 Dimitrie O. Paun (functions marked "From Wine")
 * Copyright 1997 Bertho A. Stultiens (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "gui_edge.h"

#include "draw.h"
#include "gui_paint.h"

typedef struct Ring
{
    bool present;
    GfxColor top_left;
    GfxColor bottom_right;
} Ring;

static GfxColor color(uint32_t index)
{
    return gui_system_color(index);
}

/* A NULL surface works out the rectangle and the answer without drawing. */
static void fill(GfxSurface *surface, const GfxRect *clip, GfxRect rect, GfxColor fill_color)
{
    if (surface != NULL) {
        gfx_fill_rect(surface, clip, rect, fill_color);
    }
}

/*
 * One ring's colours (Q19DRAW): raised outer light/dark shadow, sunken outer
 * shadow/highlight, raised inner highlight/shadow, sunken inner dark
 * shadow/light. BF_SOFT gives the top and left the other ring's colour of the
 * same kind.
 */
/* From Wine's UITOOLS95_DrawRectEdge (user32/uitools.c), changed from September 2026 on. */
static Ring ring_of(uint32_t bits, bool outer, uint32_t flags)
{
    Ring ring = {bits != 0, 0, 0};
    bool raised = (bits & (outer ? GUI_BDR_RAISEDOUTER : GUI_BDR_RAISEDINNER)) != 0;
    bool soft = (flags & GUI_BF_SOFT) != 0;

    if (!ring.present) {
        return ring;
    }

    if ((flags & GUI_BF_MONO) != 0) {
        ring.top_left = color(outer ? GUI_COLOR_WINDOWFRAME : GUI_COLOR_WINDOW);
        ring.bottom_right = ring.top_left;
    } else if ((flags & GUI_BF_FLAT) != 0) {
        ring.top_left = color(outer ? GUI_COLOR_BTNSHADOW : GUI_COLOR_BTNFACE);
        ring.bottom_right = ring.top_left;
    } else if (raised) {
        ring.top_left = color((outer != soft) ? GUI_COLOR_3DLIGHT : GUI_COLOR_BTNHIGHLIGHT);
        ring.bottom_right = color(outer ? GUI_COLOR_3DDKSHADOW : GUI_COLOR_BTNSHADOW);
    } else {
        ring.top_left = color((outer != soft) ? GUI_COLOR_BTNSHADOW : GUI_COLOR_3DDKSHADOW);
        ring.bottom_right = color(outer ? GUI_COLOR_BTNHIGHLIGHT : GUI_COLOR_3DLIGHT);
    }

    return ring;
}

/* One ring on the named sides, then the rectangle moved in past it. */
/* From Wine's UITOOLS95_DrawRectEdge (user32/uitools.c), changed from September 2026 on. */
static RECT draw_ring(GfxSurface *surface, const GfxRect *clip, RECT rect, Ring ring,
                      uint32_t flags)
{
    if (!ring.present || rect.left >= rect.right || rect.top >= rect.bottom) {
        return rect;
    }

    if ((flags & GUI_BF_TOP) != 0) {
        fill(surface, clip, gfx_rect(rect.left, rect.top, rect.right, rect.top + 1), ring.top_left);
    }
    if ((flags & GUI_BF_LEFT) != 0) {
        fill(surface, clip, gfx_rect(rect.left, rect.top, rect.left + 1, rect.bottom),
             ring.top_left);
    }
    if ((flags & GUI_BF_BOTTOM) != 0) {
        fill(surface, clip, gfx_rect(rect.left, rect.bottom - 1, rect.right, rect.bottom),
             ring.bottom_right);
    }
    if ((flags & GUI_BF_RIGHT) != 0) {
        fill(surface, clip, gfx_rect(rect.right - 1, rect.top, rect.right, rect.bottom),
             ring.bottom_right);
    }

    rect.left += (flags & GUI_BF_LEFT) != 0 ? 1 : 0;
    rect.top += (flags & GUI_BF_TOP) != 0 ? 1 : 0;
    rect.right -= (flags & GUI_BF_RIGHT) != 0 ? 1 : 0;
    rect.bottom -= (flags & GUI_BF_BOTTOM) != 0 ? 1 : 0;

    return rect;
}

bool gui_edge_draw(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t edge,
                   uint32_t flags)
{
    if ((flags & GUI_BF_DIAGONAL) != 0) {
        return true;
    }

    RECT inside = draw_ring(surface, clip, *rect, ring_of(edge & 0x3U, true, flags), flags);

    inside = draw_ring(surface, clip, inside, ring_of(edge & 0xCU, false, flags), flags);
    if ((flags & GUI_BF_MIDDLE) != 0 && inside.left < inside.right && inside.top < inside.bottom) {
        fill(surface, clip, gfx_rect(inside.left, inside.top, inside.right, inside.bottom),
             color(GUI_COLOR_BTNFACE));
    }
    if ((flags & GUI_BF_ADJUST) != 0) {
        *rect = inside;
    }

    return true;
}

/*
 * What each pixel of a check box or a radio button is, both 12 pixels square:
 * 'G' shadow, 'K' dark shadow, 'W' highlight, 'S' light, 'w' the window's
 * colour, 'k' the mark in the window's text colour, '.' left alone. The box is
 * a sunken edge of two lines, the mark two pixels in each of five columns, and
 * the radio button two rings round a point between the pixels, dark towards
 * the upper left and lit towards the lower right. The look is Windows 95's
 * (Q19DRAW).
 */
#define GLYPH_SIZE 12

static char check_glyph(int32_t x, int32_t y)
{
    int32_t dark = x < y ? x : y;
    int32_t lit = GLYPH_SIZE - 1 - (x > y ? x : y);

    if (dark >= 2 && lit >= 2) {
        return 'w';
    }
    /* The lit lines have the corners where the two meet. */
    if (lit <= dark) {
        return lit == 0 ? 'W' : 'S';
    }

    return dark == 0 ? 'G' : 'K';
}

/* The mark over the box's inside, its rows 2 to 6: a step down and three up. */
static char check_mark(int32_t x, int32_t y)
{
    int32_t column = x - 4;
    int32_t top = column < 1 ? 4 : 6 - column;

    return column >= 0 && column < 5 && y >= top && y < top + 2 ? 'k' : '.';
}

static char radio_glyph(int32_t x, int32_t y)
{
    /* Everything is doubled here, since the middle lies between two pixels. */
    int32_t across = 2 * x - (GLYPH_SIZE - 1);
    int32_t down = 2 * y - (GLYPH_SIZE - 1);
    int32_t away = across * across + down * down;
    bool lit = across + down > 0 || (across + down == 0 && down > 0);

    if (away > 130) {
        return '.';
    }
    if (away > 98) {
        return lit ? 'W' : 'G';
    }
    if (away > 58) {
        return lit ? 'S' : 'K';
    }

    return 'W';
}

static bool glyph_color(char code, GfxColor *color_out)
{
    switch (code) {
    case 'G':
        *color_out = color(GUI_COLOR_BTNSHADOW);
        return true;
    case 'K':
        *color_out = color(GUI_COLOR_3DDKSHADOW);
        return true;
    case 'W':
        *color_out = color(GUI_COLOR_BTNHIGHLIGHT);
        return true;
    case 'S':
        *color_out = color(GUI_COLOR_3DLIGHT);
        return true;
    case 'w':
        *color_out = color(GUI_COLOR_WINDOW);
        return true;
    case 'k':
        *color_out = color(GUI_COLOR_WINDOWTEXT);
        return true;
    default:
        return false;
    }
}

static void draw_glyph(GfxSurface *surface, const GfxRect *clip, char (*at)(int32_t x, int32_t y),
                       int32_t left, int32_t top)
{
    for (int32_t y = 0; y < GLYPH_SIZE; y++) {
        for (int32_t x = 0; x < GLYPH_SIZE; x++) {
            GfxColor pixel;

            if (glyph_color(at(x, y), &pixel)) {
                fill(surface, clip, gfx_rect(left + x, top + y, left + x + 1, top + y + 1), pixel);
            }
        }
    }
}

static void draw_push(GfxSurface *surface, const GfxRect *clip, RECT rect, uint32_t state)
{
    if ((state & GUI_DFCS_FLAT) != 0) {
        (void) gui_edge_draw(surface, clip, &rect, GUI_EDGE_RAISED,
                             GUI_BF_RECT | GUI_BF_FLAT | GUI_BF_MIDDLE);
        return;
    }
    if ((state & (GUI_DFCS_PUSHED | GUI_DFCS_CHECKED)) == 0) {
        (void) gui_edge_draw(surface, clip, &rect, GUI_EDGE_RAISED,
                             GUI_BF_RECT | GUI_BF_SOFT | GUI_BF_MIDDLE);
        return;
    }

    (void) gui_edge_draw(surface, clip, &rect, GUI_EDGE_SUNKEN,
                         GUI_BF_RECT | GUI_BF_SOFT | GUI_BF_ADJUST);
    /* A checked one is lighter; Windows 95's reads back as highlight throughout. */
    fill(surface, clip, gfx_rect(rect.left, rect.top, rect.right, rect.bottom),
         color((state & GUI_DFCS_CHECKED) != 0 ? GUI_COLOR_BTNHIGHLIGHT : GUI_COLOR_BTNFACE));
}

bool gui_edge_frame_control(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t type,
                            uint32_t state)
{
    if (type != GUI_DFC_BUTTON) {
        return false;
    }

    int32_t glyph_left = rect->left + (rect->right - rect->left - GLYPH_SIZE) / 2;
    int32_t glyph_top = rect->top + (rect->bottom - rect->top - GLYPH_SIZE) / 2;

    switch (state & GUI_DFCS_TYPEMASK) {
    case GUI_DFCS_BUTTONPUSH:
        draw_push(surface, clip, *rect, state);
        break;
    case GUI_DFCS_BUTTONCHECK:
        draw_glyph(surface, clip, check_glyph, glyph_left, glyph_top);
        if ((state & GUI_DFCS_CHECKED) != 0) {
            draw_glyph(surface, clip, check_mark, glyph_left, glyph_top);
        }
        break;
    case GUI_DFCS_BUTTONRADIO:
        /* A checked one's dot was not measured (PROVISIONAL): only the ring is drawn. */
        draw_glyph(surface, clip, radio_glyph, glyph_left, glyph_top);
        break;
    default:
        break;
    }

    if ((state & GUI_DFCS_ADJUSTRECT) != 0) {
        rect->left += 2;
        rect->top += 2;
        rect->right -= 2;
        rect->bottom -= 2;
    }

    return true;
}
