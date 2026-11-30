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
    ShapePolygon,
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
    GfxShapeStyle style = {0, 0, false, 0, dc->rop2, NULL};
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
            case ShapePolygon:
                gfx_draw_polygon(surface, &limit, shape->points, shape->count, &shape->style);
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

/*
 * The points are read before anything is drawn; fewer than two, more than
 * this draws, or points it cannot read answer FALSE (PROVISIONAL).
 */
BOOL WINAPI g32_Polygon(DWORD hdc, const POINT *lpPoints, LONG nCount)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t count =
        nCount < 2 || (uint32_t) nCount > GFX_POLYGON_MAX_POINTS ? 0 : (uint32_t) nCount;

    if (dc != NULL && !dc->information && count != 0 &&
        process_copy_in(polygon_given, lpPoints, count * sizeof(POINT))) {
        for (uint32_t index = 0; index < count; index++) {
            polygon_points[index].x = gui_dc_screen_x(dc, polygon_given[index].x);
            polygon_points[index].y = gui_dc_screen_y(dc, polygon_given[index].y);
        }

        Shape shape = {ShapePolygon, gfx_rect(0, 0, 0, 0), style_of(dc), polygon_points, count};

        draw(dc, &shape);
        drawn = TRUE;
    }

    gui_gateway_leave(&call);

    return drawn;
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
