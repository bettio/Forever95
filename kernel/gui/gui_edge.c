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
#include "gui_region.h"
#include "shape.h"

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

/*
 * Where a piece of a figure is on the surface. One that the figure has no
 * room for ends before it begins, and must not become one that the DC's
 * mapping has turned round.
 */
static GfxRect piece_on(const GuiEdgePlace *place, GfxRect piece)
{
    if (place->dc == NULL || gfx_rect_is_empty(piece)) {
        return piece;
    }

    RECT area =
        gui_dc_screen_area(place->dc, (RECT) {piece.left, piece.top, piece.right, piece.bottom});

    return gfx_rect(area.left, area.top, area.right, area.bottom);
}

/* A piece of a figure. With no surface only the rectangle and the answer are worked out. */
static void fill(const GuiEdgePlace *place, GfxRect piece, GfxColor fill_color)
{
    if (place->surface != NULL) {
        gfx_fill_rect(place->surface, place->clip, piece_on(place, piece), fill_color);
    }
}

static GfxPoint point_on(const GuiEdgePlace *place, int32_t x, int32_t y)
{
    if (place->dc != NULL) {
        return (GfxPoint) {gui_dc_screen_x(place->dc, x), gui_dc_screen_y(place->dc, y)};
    }

    return (GfxPoint) {x, y};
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
static RECT draw_ring(const GuiEdgePlace *place, RECT rect, Ring ring, uint32_t flags)
{
    if (!ring.present || rect.left >= rect.right || rect.top >= rect.bottom) {
        return rect;
    }

    if ((flags & GUI_BF_TOP) != 0) {
        fill(place, gfx_rect(rect.left, rect.top, rect.right, rect.top + 1), ring.top_left);
    }
    if ((flags & GUI_BF_LEFT) != 0) {
        fill(place, gfx_rect(rect.left, rect.top, rect.left + 1, rect.bottom), ring.top_left);
    }
    if ((flags & GUI_BF_BOTTOM) != 0) {
        fill(place, gfx_rect(rect.left, rect.bottom - 1, rect.right, rect.bottom),
             ring.bottom_right);
    }
    if ((flags & GUI_BF_RIGHT) != 0) {
        fill(place, gfx_rect(rect.right - 1, rect.top, rect.right, rect.bottom), ring.bottom_right);
    }

    rect.left += (flags & GUI_BF_LEFT) != 0 ? 1 : 0;
    rect.top += (flags & GUI_BF_TOP) != 0 ? 1 : 0;
    rect.right -= (flags & GUI_BF_RIGHT) != 0 ? 1 : 0;
    rect.bottom -= (flags & GUI_BF_BOTTOM) != 0 ? 1 : 0;

    return rect;
}

static void line(const GuiEdgePlace *place, int32_t x0, int32_t y0, int32_t x1, int32_t y1,
                 GfxColor line_color)
{
    if (place->surface != NULL) {
        GfxPoint from = point_on(place, x0, y0);
        GfxPoint to = point_on(place, x1, y1);

        gfx_draw_line(place->surface, place->clip, from.x, from.y, to.x, to.y, line_color, 0);
    }
}

/*
 * A diagonal edge (BF_DIAGONAL) is two lines across a square of the
 * rectangle's smaller side, the outer one in the outer ring's colour and the
 * inner one beside it in the inner ring's, both the bottom right colours
 * when BF_BOTTOM is named and the top left ones otherwise. The ends follow
 * Wine's drawing, which gives Windows 95's pixels for the trackbar's pointed
 * thumb (Q48CCA, track_draw: its soft top-left half and its bottom-left
 * half); BF_MIDDLE fills the side the named corner is on with the face
 * colour, and BF_ADJUST moves the named sides in past the lines (PROVISIONAL
 * beyond those two halves).
 */
/* From Wine's UITOOLS95_DrawDiagEdge (user32/uitools.c), changed from November 2026 on. */
static void draw_diagonal(const GuiEdgePlace *place, RECT *rect, uint32_t edge, uint32_t flags)
{
    int32_t width = rect->right - rect->left;
    int32_t height = rect->bottom - rect->top;
    int32_t small = width < height ? width : height;
    bool bottom = (flags & GUI_BF_BOTTOM) != 0;
    Ring outer = ring_of(edge & 0x3U, true, flags);
    Ring inner = ring_of(edge & 0xCU, false, flags);
    int32_t add = (outer.present ? 1 : 0) + (inner.present ? 1 : 0);
    int32_t spx;
    int32_t spy;
    int32_t epx;
    int32_t epy;
    int32_t ix0;
    int32_t iy0;
    int32_t ix1;
    int32_t iy1;
    GfxPoint points[4];

    switch (flags & GUI_BF_RECT) {
    case 0:
    case GUI_BF_LEFT:
    case GUI_BF_BOTTOM:
    case GUI_BF_LEFT | GUI_BF_BOTTOM:
        epx = rect->left - 1;
        spx = epx + small;
        epy = rect->bottom;
        spy = epy - small;
        break;
    case GUI_BF_LEFT | GUI_BF_TOP:
    case GUI_BF_RIGHT | GUI_BF_BOTTOM:
        epx = rect->left - 1;
        spx = epx + small;
        epy = rect->top - 1;
        spy = epy + small;
        break;
    default:
        spx = rect->left;
        epx = spx + small;
        spy = rect->bottom - 1;
        epy = spy - small;
        break;
    }

    if (outer.present) {
        line(place, spx, spy, epx, epy, bottom ? outer.bottom_right : outer.top_left);
    }

    switch (flags & GUI_BF_RECT) {
    case GUI_BF_BOTTOM | GUI_BF_RIGHT:
        ix0 = spx - 1;
        iy0 = spy;
        ix1 = epx;
        iy1 = epy + 1;
        points[0] = (GfxPoint) {spx - add, spy};
        points[1] = (GfxPoint) {rect->left, rect->bottom - 1};
        points[2] = (GfxPoint) {epx + 1, epy + 1 + add};
        points[3] = points[2];
        break;
    case GUI_BF_BOTTOM | GUI_BF_RIGHT | GUI_BF_TOP:
    case GUI_BF_RECT:
    case GUI_BF_TOP | GUI_BF_RIGHT:
    case GUI_BF_RIGHT | GUI_BF_TOP | GUI_BF_LEFT:
        ix0 = spx + 1;
        iy0 = spy;
        ix1 = epx;
        iy1 = epy + 1;
        points[0] = (GfxPoint) {epx - 1, epy + 1 + add};
        points[1] = (GfxPoint) {rect->right - 1, rect->top + add};
        points[2] = (GfxPoint) {rect->right - 1, rect->bottom - 1};
        points[3] = (GfxPoint) {spx + add, spy};
        break;
    case GUI_BF_TOP | GUI_BF_LEFT:
        ix0 = spx;
        iy0 = spy - 1;
        ix1 = epx + 1;
        iy1 = epy;
        points[0] = (GfxPoint) {epx + 1 + add, epy + 1};
        points[1] = (GfxPoint) {rect->right - 1, rect->top};
        points[2] = (GfxPoint) {rect->right - 1, rect->bottom - 1 - add};
        points[3] = (GfxPoint) {spx, spy - add};
        break;
    case GUI_BF_TOP:
    case GUI_BF_BOTTOM | GUI_BF_TOP:
    case GUI_BF_BOTTOM | GUI_BF_TOP | GUI_BF_LEFT:
        ix0 = spx + 1;
        iy0 = spy - 1;
        ix1 = epx;
        iy1 = epy;
        points[0] = (GfxPoint) {epx - 1, epy + 1};
        points[1] = (GfxPoint) {rect->right - 1, rect->top};
        points[2] = (GfxPoint) {rect->right - 1, rect->bottom - 1 - add};
        points[3] = (GfxPoint) {spx + add, spy - add};
        break;
    case GUI_BF_RIGHT:
    case GUI_BF_RIGHT | GUI_BF_LEFT:
    case GUI_BF_RIGHT | GUI_BF_LEFT | GUI_BF_BOTTOM:
        ix0 = spx;
        iy0 = spy;
        ix1 = epx - 1;
        iy1 = epy + 1;
        points[0] = (GfxPoint) {spx, spy};
        points[1] = (GfxPoint) {rect->left, rect->top + add};
        points[2] = (GfxPoint) {epx - 1 - add, epy + 1 + add};
        points[3] = points[2];
        break;
    default:
        ix0 = spx - 1;
        iy0 = spy;
        ix1 = epx;
        iy1 = epy - 1;
        points[0] = (GfxPoint) {spx - add, spy};
        points[1] = (GfxPoint) {rect->left, rect->top};
        points[2] = (GfxPoint) {epx + 1, epy - 1 - add};
        points[3] = points[2];
        break;
    }

    if (inner.present) {
        line(place, ix0, iy0, ix1, iy1, bottom ? inner.bottom_right : inner.top_left);
    }

    if ((flags & GUI_BF_MIDDLE) != 0 && place->surface != NULL) {
        GfxShapeStyle face = {1, color(GUI_COLOR_BTNFACE), true, color(GUI_COLOR_BTNFACE), 0, NULL};

        for (uint32_t index = 0; index < 4U; index++) {
            points[index] = point_on(place, points[index].x, points[index].y);
        }
        gfx_draw_polygon(place->surface, place->clip, points, 4, &face);
    }

    if ((flags & GUI_BF_ADJUST) != 0) {
        rect->left += (flags & GUI_BF_LEFT) != 0 ? add : 0;
        rect->right -= (flags & GUI_BF_RIGHT) != 0 ? add : 0;
        rect->top += (flags & GUI_BF_TOP) != 0 ? add : 0;
        rect->bottom -= (flags & GUI_BF_BOTTOM) != 0 ? add : 0;
    }
}

bool gui_edge_draw_at(const GuiEdgePlace *place, RECT *rect, uint32_t edge, uint32_t flags)
{
    if ((flags & GUI_BF_DIAGONAL) != 0) {
        draw_diagonal(place, rect, edge, flags);
        return true;
    }

    RECT inside = draw_ring(place, *rect, ring_of(edge & 0x3U, true, flags), flags);

    inside = draw_ring(place, inside, ring_of(edge & 0xCU, false, flags), flags);
    if ((flags & GUI_BF_MIDDLE) != 0 && inside.left < inside.right && inside.top < inside.bottom) {
        fill(place, gfx_rect(inside.left, inside.top, inside.right, inside.bottom),
             color(GUI_COLOR_BTNFACE));
    }
    if ((flags & GUI_BF_ADJUST) != 0) {
        *rect = inside;
    }

    return true;
}

bool gui_edge_draw(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t edge,
                   uint32_t flags)
{
    return gui_edge_draw_at(&(GuiEdgePlace) {surface, clip, NULL}, rect, edge, flags);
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

static void draw_glyph(const GuiEdgePlace *place, char (*at)(int32_t x, int32_t y), int32_t left,
                       int32_t top)
{
    for (int32_t y = 0; y < GLYPH_SIZE; y++) {
        for (int32_t x = 0; x < GLYPH_SIZE; x++) {
            GfxColor pixel;

            if (glyph_color(at(x, y), &pixel)) {
                fill(place, gfx_rect(left + x, top + y, left + x + 1, top + y + 1), pixel);
            }
        }
    }
}

/*
 * What a checked button has inside: a checkerboard of face and highlight,
 * face where x+y counted from the button's corner is even (Q19DRAW,
 * push_checked; the 16-colour screen read it as highlight throughout). Its
 * squares are pixels in a DC that scales too, as a brush's are (PROVISIONAL).
 */
static void draw_checks(const GuiEdgePlace *place, GfxRect inside, GfxRect button)
{
    if (place->surface == NULL) {
        return;
    }

    GfxRect area = gfx_rect_intersect(piece_on(place, inside), gfx_surface_bounds(place->surface));
    GfxRect whole = piece_on(place, button);
    GfxColor colors[2] = {color(GUI_COLOR_BTNFACE), color(GUI_COLOR_BTNHIGHLIGHT)};

    if (place->clip != NULL) {
        area = gfx_rect_intersect(area, *place->clip);
    }
    for (int32_t y = area.top; y < area.bottom; y++) {
        for (int32_t x = area.left; x < area.right; x++) {
            uint32_t from_corner =
                (uint32_t) x - (uint32_t) whole.left + (uint32_t) y - (uint32_t) whole.top;

            gfx_fill_rect(place->surface, NULL, gfx_rect(x, y, x + 1, y + 1),
                          colors[from_corner % 2U]);
        }
    }
}

static void draw_push(const GuiEdgePlace *place, RECT rect, uint32_t state)
{
    if ((state & GUI_DFCS_FLAT) != 0) {
        (void) gui_edge_draw_at(place, &rect, GUI_EDGE_RAISED,
                                GUI_BF_RECT | GUI_BF_FLAT | GUI_BF_MIDDLE);
        return;
    }
    if ((state & (GUI_DFCS_PUSHED | GUI_DFCS_CHECKED)) == 0) {
        (void) gui_edge_draw_at(place, &rect, GUI_EDGE_RAISED,
                                GUI_BF_RECT | GUI_BF_SOFT | GUI_BF_MIDDLE);
        return;
    }

    GfxRect button = gfx_rect(rect.left, rect.top, rect.right, rect.bottom);

    (void) gui_edge_draw_at(place, &rect, GUI_EDGE_SUNKEN,
                            GUI_BF_RECT | GUI_BF_SOFT | GUI_BF_ADJUST);

    GfxRect inside = gfx_rect(rect.left, rect.top, rect.right, rect.bottom);

    if ((state & GUI_DFCS_CHECKED) == 0) {
        fill(place, inside, color(GUI_COLOR_BTNFACE));
    } else {
        draw_checks(place, inside, button);
    }
}

/*
 * A scroll arrow's triangle is as deep as its cell's square allows: 29% of
 * the square less its two edge pixels, rounded down, and its base as wide as
 * that twice over plus one; four deep in a 16 or 17 pixel cell (Q23SCROL), two
 * in a 10 pixel one and three in a 15 pixel one (Q32SBAR, h_30, h_20, h_t10,
 * v_20). Those four cells hold the factor only between 28.6% and 30.7%; in a
 * 12 pixel cell Windows 95's is three deep, and ours two. Across, it sits at the
 * middle of the square, which has what is left over of the cell on both sides
 * and an odd pixel after it: in cells 17, 19 and up to 25 across, of 16 along,
 * a pixel before the cell's own middle (asked of Windows 95, 2026-12-30).
 * Along, it starts where its depth leaves equal room, a left
 * arrow three or more deep a pixel before that and a right arrow an odd number
 * deep a pixel after (Q32SBAR). An up arrow starts 34% of its cell's
 * square down that square, rounded up, the square at the cell's middle: 6
 * in the squares of 15, 16 and 17 pixels (Q32SBAR, Q23SCROL up.17) and 4 in
 * an up-down's 9 pixel button (Q48CCA), which every factor above a third and
 * up to 35.3% gives; no half of the room left over would. A down arrow is
 * that one turned over in the square: 3 down in a 9 pixel button (GALLERY's
 * up-downs, shot G02), and 6 in the squares of 15 and 16 pixels, where both
 * come to the same (Q32SBAR; Q33COMBO's drop button, 16 by 17). A down
 * arrow in a square of 17 and an arrow of odd depth pointing up or down
 * were never measured (PROVISIONAL).
 */
/* From Wine's UITOOLS95_DrawFrameScroll (user32/uitools.c), changed from September 2026 on. */
static int32_t arrow_depth(int32_t width, int32_t height)
{
    int32_t square = width < height ? width : height;

    return 290 * (square - 2) / 1000;
}

static void draw_arrow(const GuiEdgePlace *place, RECT rect, uint32_t kind, int32_t shift,
                       GfxColor arrow_color)
{
    int32_t width = rect.right - rect.left;
    int32_t height = rect.bottom - rect.top;
    int32_t depth = arrow_depth(width, height);
    int32_t square = width < height ? width : height;
    int32_t square_left = rect.left + (width - square) / 2;
    int32_t square_top = rect.top + (height - square) / 2;
    int32_t middle_x = square_left + (square - 1) / 2 + shift;
    int32_t middle_y = square_top + (square - 1) / 2 + shift;
    int32_t up_top = square_top + (34 * square + 99) / 100;
    int32_t top = (kind == GUI_DFCS_SCROLLDOWN || kind == GUI_DFCS_SCROLLCOMBOBOX
                       ? 2 * square_top + square - up_top - depth
                       : up_top) +
                  shift;
    int32_t left = rect.left + (width - depth) / 2 + shift;

    for (int32_t step = 0; step < depth; step++) {
        int32_t widening = depth - 1 - step;

        switch (kind) {
        case GUI_DFCS_SCROLLUP:
            fill(place, gfx_rect(middle_x - step, top + step, middle_x + step + 1, top + step + 1),
                 arrow_color);
            break;
        case GUI_DFCS_SCROLLDOWN:
        case GUI_DFCS_SCROLLCOMBOBOX:
            fill(place,
                 gfx_rect(middle_x - widening, top + step, middle_x + widening + 1, top + step + 1),
                 arrow_color);
            break;
        case GUI_DFCS_SCROLLLEFT: {
            int32_t tip = depth >= 3 ? left - 1 : left;

            fill(place, gfx_rect(tip + step, middle_y - step, tip + step + 1, middle_y + step + 1),
                 arrow_color);
            break;
        }
        case GUI_DFCS_SCROLLRIGHT:
        default: {
            int32_t base = left + depth % 2;

            fill(place,
                 gfx_rect(base + step, middle_y - widening, base + step + 1,
                          middle_y + widening + 1),
                 arrow_color);
            break;
        }
        }
    }
}

/*
 * The size grip's diagonals, from the bottom right corner: three lines of
 * highlight, shadow, shadow, then a gap, eleven pixels in (Q23SCROL).
 */
#define GRIP_REACH 11

static void draw_grip(const GuiEdgePlace *place, RECT rect)
{
    static const uint32_t stripes[] = {GUI_COLOR_BTNHIGHLIGHT, GUI_COLOR_BTNSHADOW,
                                       GUI_COLOR_BTNSHADOW, GUI_COLOR_BTNFACE};

    fill(place, gfx_rect(rect.left, rect.top, rect.right, rect.bottom), color(GUI_COLOR_BTNFACE));
    for (int32_t down = GRIP_REACH; down >= 0; down--) {
        for (int32_t across = GRIP_REACH - down; across >= 0; across--) {
            int32_t x = rect.right - 1 - across;
            int32_t y = rect.bottom - 1 - down;

            if (x >= rect.left && y >= rect.top) {
                fill(place, gfx_rect(x, y, x + 1, y + 1),
                     color(stripes[(GRIP_REACH - across - down) % 4]));
            }
        }
    }
}

/* From Wine's UITOOLS95_DrawFrameScroll (user32/uitools.c), changed from September 2026 on. */
static void draw_scroll(const GuiEdgePlace *place, RECT rect, uint32_t state)
{
    uint32_t kind = state & GUI_DFCS_TYPEMASK;
    RECT face = rect;

    if (kind == GUI_DFCS_SCROLLSIZEGRIP) {
        draw_grip(place, rect);
        return;
    }

    if ((state & GUI_DFCS_FLAT) != 0) {
        (void) gui_edge_draw_at(place, &face, GUI_EDGE_RAISED,
                                GUI_BF_RECT | GUI_BF_FLAT | GUI_BF_MIDDLE);
    } else {
        (void) gui_edge_draw_at(place, &face,
                                (state & GUI_DFCS_PUSHED) != 0 ? GUI_EDGE_SUNKEN : GUI_EDGE_RAISED,
                                GUI_BF_RECT | GUI_BF_MIDDLE);
    }

    /* A flat arrow pushed moves too, as a scroll bar's held one does (Q23SCROL, held_arrow). */
    int32_t shift = (state & GUI_DFCS_PUSHED) != 0 ? 1 : 0;

    if ((state & GUI_DFCS_INACTIVE) != 0) {
        draw_arrow(place, rect, kind, shift + 1, color(GUI_COLOR_BTNHIGHLIGHT));
        draw_arrow(place, rect, kind, shift, color(GUI_COLOR_BTNSHADOW));
    } else {
        draw_arrow(place, rect, kind, shift, color(GUI_COLOR_BTNTEXT));
    }
}

RECT gui_edge_reach(RECT rect)
{
    uint32_t back_x = rect.right < rect.left ? (uint32_t) rect.left - (uint32_t) rect.right : 0;
    uint32_t back_y = rect.bottom < rect.top ? (uint32_t) rect.top - (uint32_t) rect.bottom : 0;

    return gui_rect_around(rect, GLYPH_SIZE / 2 + (back_x > back_y ? back_x : back_y));
}

bool gui_edge_frame_control_at(const GuiEdgePlace *place, RECT *rect, uint32_t type, uint32_t state)
{
    if (type == GUI_DFC_SCROLL) {
        draw_scroll(place, *rect, state);
    }
    if (type != GUI_DFC_BUTTON) {
        return type == GUI_DFC_SCROLL;
    }

    int32_t glyph_left = rect->left + (rect->right - rect->left - GLYPH_SIZE) / 2;
    int32_t glyph_top = rect->top + (rect->bottom - rect->top - GLYPH_SIZE) / 2;

    switch (state & GUI_DFCS_TYPEMASK) {
    case GUI_DFCS_BUTTONPUSH:
        draw_push(place, *rect, state);
        break;
    case GUI_DFCS_BUTTONCHECK:
        draw_glyph(place, check_glyph, glyph_left, glyph_top);
        if ((state & GUI_DFCS_CHECKED) != 0) {
            draw_glyph(place, check_mark, glyph_left, glyph_top);
        }
        break;
    case GUI_DFCS_BUTTONRADIO:
        /* A checked one's dot was not measured (PROVISIONAL): only the ring is drawn. */
        draw_glyph(place, radio_glyph, glyph_left, glyph_top);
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

bool gui_edge_frame_control(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t type,
                            uint32_t state)
{
    return gui_edge_frame_control_at(&(GuiEdgePlace) {surface, clip, NULL}, rect, type, state);
}
