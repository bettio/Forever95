/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "process.h"
#include "shape.h"
#include "user32_internal.h"

typedef enum
{
    ShapeLine,
    ShapeRectangle,
    ShapeEllipse,
    ShapeRoundRect,
    ShapePolygon,
    ShapePolyline,
    ShapeArc
} shape_kind_t;

typedef struct Shape
{
    shape_kind_t kind;
    /* In screen coordinates. */
    GfxRect box;
    GfxShapeStyle style;
    /* A polygon's points, or an arc's start and end, in screen coordinates. */
    const GfxPoint *points;
    uint32_t count;
} Shape;

/* A polygon's points as Polygon read them, kept off the kernel's stack. */
static POINT polygon_given[GFX_POLYGON_MAX_POINTS];
static GfxPoint polygon_points[GFX_POLYGON_MAX_POINTS];

static GfxRect to_gfx(RECT rect)
{
    return gfx_rect(rect.left, rect.top, rect.right, rect.bottom);
}

/* The DC's pen, brush and mix as the rasterizer wants them. */
/* A shape's patterned brush, laid out for the one shape being drawn. */
static GfxBrush shape_brush;

/*
 * The DC's pen and brush; a hatched or patterned brush fills with its
 * cells, laid as a blit lays them (Q52BMP2, rect_h and rect_p).
 */
static GfxShapeStyle style_of(const GuiDc *dc)
{
    GfxShapeStyle style = {0, 0, false, 0, dc->rop2, NULL, dc->poly_fill_mode == GUI_WINDING};
    GuiGdiObject object;
    GuiGdiObjects *gdi = &user32_desktop()->gdi;

    if (gui_gdi_find(gdi, dc->pen, &object) && object.visible) {
        style.pen_width = object.width;
        style.pen = object.color;
    }

    if (gui_gdi_find(gdi, dc->brush, &object) && object.visible) {
        style.has_brush = true;
        style.brush = object.color;
        if (gdi32_brush(dc, dc->brush, &shape_brush) && shape_brush.patterned) {
            style.pattern = &shape_brush;
        }
    }

    return style;
}

/*
 * What is visible of the DC's window at this moment, as every drawing call
 * clips to, and what its clip allows of it.
 */
static void draw(const GuiDc *dc, const Shape *shape)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiRegion visible;
    User32Parts parts;
    const GuiRegion *part;

    int32_t pen = (int32_t) shape->style.pen_width + 1;

    user32_dc_drawing(dc, (RECT) {shape->box.left - pen, shape->box.top - pen,
                                  shape->box.right + pen, shape->box.bottom + pen});
    if (surface == NULL || !user32_dc_visible(dc, dc->clip, &visible)) {
        return;
    }

    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t index = 0; index < part->count; index++) {
            GfxRect limit = to_gfx(part->rects[index]);

            switch (shape->kind) {
            case ShapeLine:
                gfx_draw_wide_line(surface, &limit, shape->box.left, shape->box.top,
                                   shape->box.right, shape->box.bottom, shape->style.pen_width,
                                   shape->style.pen, shape->style.mix);
                break;
            case ShapeRectangle:
                gfx_draw_rectangle(surface, &limit, shape->box, &shape->style);
                break;
            case ShapeEllipse:
                gfx_draw_ellipse(surface, &limit, shape->box, &shape->style);
                break;
            case ShapeRoundRect:
                gfx_draw_round_rect(surface, &limit, shape->box, shape->points[0].x,
                                    shape->points[0].y, &shape->style);
                break;
            case ShapePolygon:
                gfx_draw_polygon(surface, &limit, shape->points, shape->count, &shape->style);
                break;
            case ShapePolyline:
                gfx_draw_polyline(surface, &limit, shape->points, shape->count, &shape->style);
                break;
            case ShapeArc:
                gfx_draw_arc(surface, &limit, shape->box, shape->points[0], shape->points[1],
                             &shape->style);
                break;
            }
        }
    }
    user32_dc_end(dc, &visible);
}

/* The position moves to the end even when the pen draws nothing. */
BOOL WINAPI g32_LineTo(DWORD hdc, LONG nXEnd, LONG nYEnd)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        Shape shape = {ShapeLine,
                       gfx_rect(gui_dc_screen_x(dc, dc->position_x),
                                gui_dc_screen_y(dc, dc->position_y), gui_dc_screen_x(dc, nXEnd),
                                gui_dc_screen_y(dc, nYEnd)),
                       style_of(dc)};

        if (shape.style.pen_width != 0) {
            draw(dc, &shape);
        }
        dc->position_x = nXEnd;
        dc->position_y = nYEnd;
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

static BOOL draw_box(shape_kind_t kind, DWORD hdc, LONG left, LONG top, LONG right, LONG bottom)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    /* An information context has nothing to draw on (Q53GAME icdraw). */
    if (dc != NULL && !dc->information) {
        Shape shape = {kind,
                       gfx_rect(gui_dc_screen_x(dc, left), gui_dc_screen_y(dc, top),
                                gui_dc_screen_x(dc, right), gui_dc_screen_y(dc, bottom)),
                       style_of(dc), NULL, 0};

        draw(dc, &shape);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_Rectangle(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect)
{
    return draw_box(ShapeRectangle, hdc, nLeftRect, nTopRect, nRightRect, nBottomRect);
}

BOOL WINAPI g32_Ellipse(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect)
{
    return draw_box(ShapeEllipse, hdc, nLeftRect, nTopRect, nRightRect, nBottomRect);
}

/* The box the points span, for what is told of the drawing (saved bits, a locked window). */
static GfxRect box_of(const GfxPoint *points, uint32_t count)
{
    GfxRect box = gfx_rect(points[0].x, points[0].y, points[0].x + 1, points[0].y + 1);

    for (uint32_t index = 1; index < count; index++) {
        box.left = points[index].x < box.left ? points[index].x : box.left;
        box.top = points[index].y < box.top ? points[index].y : box.top;
        box.right = points[index].x + 1 > box.right ? points[index].x + 1 : box.right;
        box.bottom = points[index].y + 1 > box.bottom ? points[index].y + 1 : box.bottom;
    }

    return box;
}

/* An ellipse's rules, its corners an ellipse of nWidth by nHeight (ADR-250, PROVISIONAL). */
BOOL WINAPI g32_RoundRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect, LONG nWidth, LONG nHeight)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !dc->information) {
        GfxPoint corner[1] = {{nWidth, nHeight}};
        Shape shape = {ShapeRoundRect,
                       gfx_rect(gui_dc_screen_x(dc, nLeftRect), gui_dc_screen_y(dc, nTopRect),
                                gui_dc_screen_x(dc, nRightRect), gui_dc_screen_y(dc, nBottomRect)),
                       style_of(dc), corner, 1};

        draw(dc, &shape);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * Points read before anything is drawn, from the DC's position first when
 * @p from_position: fewer than two, more than GFX_POLYGON_MAX_POINTS, or
 * points it cannot read draw nothing and answer FALSE (PROVISIONAL).
 */
static BOOL draw_points(shape_kind_t kind, DWORD hdc, const POINT *lpPoints, LONG nCount,
                        bool from_position)
{
    GuiCall call;
    BOOL drawn = FALSE;
    uint32_t first = from_position ? 1U : 0U;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t given = nCount < 1 ? 0 : (uint32_t) nCount;
    uint32_t count = given + first;

    if (count < 2 || count > GFX_POLYGON_MAX_POINTS) {
        count = 0;
    }
    if (dc != NULL && !dc->information && count != 0 &&
        process_copy_in(polygon_given + first, lpPoints, given * sizeof(POINT))) {
        if (from_position) {
            polygon_given[0] = (POINT) {dc->position_x, dc->position_y};
        }
        for (uint32_t index = 0; index < count; index++) {
            polygon_points[index].x = gui_dc_screen_x(dc, polygon_given[index].x);
            polygon_points[index].y = gui_dc_screen_y(dc, polygon_given[index].y);
        }

        Shape shape = {kind, box_of(polygon_points, count), style_of(dc), polygon_points, count};

        draw(dc, &shape);
        if (from_position) {
            dc->position_x = polygon_given[count - 1U].x;
            dc->position_y = polygon_given[count - 1U].y;
        }
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_Polygon(DWORD hdc, const POINT *lpPoints, LONG nCount)
{
    return draw_points(ShapePolygon, hdc, lpPoints, nCount, false);
}

/* A Bezier's points in sixteenths of a pixel, as the halving keeps them exact. */
#define BEZIER_SHIFT 4
#define BEZIER_DEPTH_MAX 6
/* A curve is halved until each piece's control polygon is this short, in sixteenths. */
#define BEZIER_PIECE (4 << BEZIER_SHIFT)

typedef struct BezierPoints
{
    GfxPoint *points;
    uint32_t count;
    uint32_t capacity;
} BezierPoints;

static int32_t abs_of(int32_t value)
{
    return value < 0 ? -value : value;
}

static int32_t control_length(const GfxPoint p[4])
{
    int32_t length = 0;

    for (uint32_t index = 0; index < 3; index++) {
        length += abs_of(p[index + 1].x - p[index].x) + abs_of(p[index + 1].y - p[index].y);
    }

    return length;
}

/* The curve halved at its middle, de Casteljau's way, until @p depth runs out; each end kept. */
static void halve(BezierPoints *out, const GfxPoint p[4], uint32_t depth)
{
    if (depth == 0) {
        if (out->count < out->capacity) {
            out->points[out->count++] =
                (GfxPoint) {(p[3].x + (1 << (BEZIER_SHIFT - 1))) >> BEZIER_SHIFT,
                            (p[3].y + (1 << (BEZIER_SHIFT - 1))) >> BEZIER_SHIFT};
        }
        return;
    }

    GfxPoint ab = {(p[0].x + p[1].x) / 2, (p[0].y + p[1].y) / 2};
    GfxPoint bc = {(p[1].x + p[2].x) / 2, (p[1].y + p[2].y) / 2};
    GfxPoint cd = {(p[2].x + p[3].x) / 2, (p[2].y + p[3].y) / 2};
    GfxPoint abc = {(ab.x + bc.x) / 2, (ab.y + bc.y) / 2};
    GfxPoint bcd = {(bc.x + cd.x) / 2, (bc.y + cd.y) / 2};
    GfxPoint middle = {(abc.x + bcd.x) / 2, (abc.y + bcd.y) / 2};
    GfxPoint first[4] = {p[0], ab, abc, middle};
    GfxPoint second[4] = {middle, bcd, cd, p[3]};

    halve(out, first, depth - 1);
    halve(out, second, depth - 1);
}

/*
 * The curves through the points, each from the end of the one before by two
 * control points to its own end, as lines through points along each: halved
 * until a piece's control polygon is four pixels or less, six times at most
 * (ADR-250, PROVISIONAL: Windows 95's own flattening, Q100GDI).
 */
static uint32_t flatten(const POINT *given, uint32_t count, GfxPoint *points, uint32_t capacity)
{
    BezierPoints out = {points, 0, capacity};

    if (count == 0 || capacity == 0) {
        return 0;
    }
    out.points[out.count++] = (GfxPoint) {given[0].x, given[0].y};
    for (uint32_t index = 0; index + 3U < count; index += 3U) {
        GfxPoint curve[4];

        for (uint32_t corner = 0; corner < 4; corner++) {
            curve[corner] = (GfxPoint) {given[index + corner].x << BEZIER_SHIFT,
                                        given[index + corner].y << BEZIER_SHIFT};
        }

        uint32_t depth = 0;
        int32_t length = control_length(curve);

        while (depth < BEZIER_DEPTH_MAX && (length >> depth) > BEZIER_PIECE) {
            depth++;
        }
        halve(&out, curve, depth);
    }

    return out.count;
}

/*
 * Beziers drawn as the lines through their flattened points, from the DC's
 * position when @p from_position, which then moves to the last point. The
 * count has to be one more than three curves' (three without the position);
 * anything else, or points it cannot read, answers FALSE.
 */
static BOOL draw_beziers(DWORD hdc, const POINT *lpPoints, LONG nCount, bool from_position)
{
    GuiCall call;
    BOOL drawn = FALSE;
    uint32_t first = from_position ? 1U : 0U;
    uint32_t given = nCount < 1 ? 0 : (uint32_t) nCount;
    uint32_t count = given + first;

    if (count < 4 || (count - 1U) % 3U != 0 || count > GFX_POLYGON_MAX_POINTS) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !dc->information &&
        process_copy_in(polygon_given + first, lpPoints, given * sizeof(POINT))) {
        if (from_position) {
            polygon_given[0] = (POINT) {dc->position_x, dc->position_y};
        }
        for (uint32_t index = 0; index < count; index++) {
            polygon_given[index].x = gui_dc_screen_x(dc, polygon_given[index].x);
            polygon_given[index].y = gui_dc_screen_y(dc, polygon_given[index].y);
        }

        uint32_t flat = flatten(polygon_given, count, polygon_points, GFX_POLYGON_MAX_POINTS);

        if (flat >= 2) {
            Shape shape = {ShapePolyline, box_of(polygon_points, flat), style_of(dc),
                           polygon_points, flat};

            draw(dc, &shape);
        }
        if (from_position) {
            dc->position_x = dc->position_x + (polygon_given[count - 1U].x - polygon_given[0].x);
            dc->position_y = dc->position_y + (polygon_given[count - 1U].y - polygon_given[0].y);
        }
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_PolyBezier(DWORD hdc, const POINT *lppt, LONG cPoints)
{
    return draw_beziers(hdc, lppt, cPoints, false);
}

BOOL WINAPI g32_PolyBezierTo(DWORD hdc, const POINT *lppt, LONG cCount)
{
    return draw_beziers(hdc, lppt, cCount, true);
}

/* Each segment as LineTo draws it; the position is neither used nor moved. */
BOOL WINAPI g32_Polyline(DWORD hdc, const POINT *lpPoints, LONG nCount)
{
    return draw_points(ShapePolyline, hdc, lpPoints, nCount, false);
}

/* From the position through the points, which the last becomes. */
BOOL WINAPI g32_PolylineTo(DWORD hdc, const POINT *lpPoints, LONG nCount)
{
    return draw_points(ShapePolyline, hdc, lpPoints, nCount, true);
}

BOOL WINAPI g32_Arc(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                    LONG nXStartArc, LONG nYStartArc, LONG nXEndArc, LONG nYEndArc)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !dc->information) {
        GfxPoint radials[2] = {
            {gui_dc_screen_x(dc, nXStartArc), gui_dc_screen_y(dc, nYStartArc)},
            {gui_dc_screen_x(dc, nXEndArc), gui_dc_screen_y(dc, nYEndArc)},
        };
        Shape shape = {ShapeArc,
                       gfx_rect(gui_dc_screen_x(dc, nLeftRect), gui_dc_screen_y(dc, nTopRect),
                                gui_dc_screen_x(dc, nRightRect), gui_dc_screen_y(dc, nBottomRect)),
                       style_of(dc), radials, 2};

        draw(dc, &shape);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * An object is no process's to give away here, and any object GDI knows
 * answers TRUE (PROVISIONAL).
 */
BOOL WINAPI g32_SetObjectOwner(DWORD hObject, DWORD hOwner)
{
    (void) hOwner;

    return g32_GetObjectType(hObject) != 0 ? TRUE : FALSE;
}

/*
 * What the screen holds under a point of the DC that can be seen; anything
 * else is CLR_INVALID. The cursor is taken off first, so it is never read.
 */
DWORD WINAPI g32_GetPixel(DWORD hdc, LONG nXPos, LONG nYPos)
{
    GuiCall call;
    DWORD colour = CLR_INVALID;

    gui_gateway_enter(&call, GuiOpGetPixel);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = dc != NULL ? user32_dc_surface(dc) : NULL;

    if (surface != NULL) {
        int32_t x = gui_dc_screen_x(dc, nXPos);
        int32_t y = gui_dc_screen_y(dc, nYPos);
        RECT point = {x, y, x + 1, y + 1};
        GuiRegion visible;

        if (user32_dc_visible(dc, point, &visible) && visible.count != 0 &&
            user32_dc_clip_holds(dc, x, y)) {
            user32_dc_read_begin(dc, &visible);
            colour = gdi32_colorref(gfx_surface_read(surface, (uint32_t) x, (uint32_t) y));
            user32_dc_read_end(dc);
        }
    }

    gui_gateway_leave(&call);

    return colour;
}

/*
 * Each point LineTo would light, from the first end towards the second, the
 * second left out, handed to the program's procedure with its data (Q53GAME
 * linedda: every line the probe drew, in both directions). A line of no
 * length has no point and answers FALSE; any other answers TRUE (Windows 95
 * answered a large odd value, which is no more than TRUE).
 */
BOOL WINAPI g32_LineDDA(LONG nXStart, LONG nYStart, LONG nXEnd, LONG nYEnd, DWORD lpLineFunc,
                        LONG lpData)
{
    GuiCall call;
    uint32_t length = gfx_line_length(nXStart, nYStart, nXEnd, nYEnd);

    if (length == 0) {
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpLineDda);

    for (uint32_t index = 0; index < length; index++) {
        int32_t x;
        int32_t y;
        uint32_t ignored;

        gfx_line_point(nXStart, nYStart, nXEnd, nYEnd, index, &x, &y);

        uint32_t arguments[3] = {(uint32_t) x, (uint32_t) y, (uint32_t) lpData};

        if (!gui_gateway_call_procedure(&call, lpLineFunc, arguments, 3, &ignored)) {
            process_abort("LineDDA depth");
        }
    }

    gui_gateway_leave(&call);

    return TRUE;
}
