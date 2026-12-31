/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "libk.h"
#include "phys.h"
#include "physmap.h"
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
    ShapePolygons,
    ShapePolyline,
    ShapeArc,
    ShapePie
} shape_kind_t;

typedef struct Shape
{
    shape_kind_t kind;
    /* In screen coordinates. */
    GfxRect box;
    GfxShapeStyle style;
    /* A polygon's points, or an arc's start and end, in screen coordinates. */
    const GfxPoint *points;
    /* How many they are; for several polygons, how many of polygon_counts count them. */
    uint32_t count;
} Shape;

/* A polygon's points as Polygon read them, kept off the kernel's stack. */
static POINT polygon_given[GFX_POLYGON_MAX_POINTS];
static GfxPoint polygon_points[GFX_POLYGON_MAX_POINTS];
/* A PolyPolygon's counts: each polygon has two points at least. */
#define POLYGONS_MOST (GFX_POLYGON_MAX_POINTS / 2U)
static uint32_t polygon_counts[POLYGONS_MOST];

static GfxRect to_gfx(RECT rect)
{
    return gfx_rect(rect.left, rect.top, rect.right, rect.bottom);
}

/* A shape's patterned brush, laid out for the one shape being drawn. */
static GfxBrush shape_brush;

/*
 * How many pixels wide a pen draws in the DC: its width through the mapping
 * across, whichever way a line goes, and never less than one (Q119MTX w0 to
 * w20).
 */
static uint32_t pen_pixels(const GuiDc *dc, const GuiGdiObject *pen)
{
    int32_t width = gui_axis_device_length(&dc->mapping.x, (int32_t) pen->width);

    return width > 1 ? (uint32_t) width : 1U;
}

uint32_t gdi32_pen_width(const GuiDc *dc)
{
    GuiGdiObject pen;

    return gui_gdi_find(&user32_desktop()->gdi, dc->pen, &pen) && pen.visible && pen.width != 0
               ? pen_pixels(dc, &pen)
               : 0;
}

/*
 * The DC's pen, brush and mix as the rasterizer wants them; a hatched or
 * patterned brush fills with its cells, laid as a blit lays them (Q52BMP2,
 * rect_h and rect_p).
 */
static GfxShapeStyle style_of(const GuiDc *dc)
{
    GfxShapeStyle style = {0, 0, false, 0, dc->rop2, NULL, dc->poly_fill_mode == GUI_WINDING};
    GuiGdiObject object;
    GuiGdiObjects *gdi = &user32_desktop()->gdi;

    if (gui_gdi_find(gdi, dc->pen, &object) && object.visible) {
        style.pen_width = pen_pixels(dc, &object);
        style.pen = gdi32_drawn_color(dc, object.color);
    }

    if (gui_gdi_find(gdi, dc->brush, &object) && object.visible) {
        style.has_brush = true;
        style.brush = gdi32_drawn_color(dc, object.color);
        if (gdi32_brush(dc, dc->brush, &shape_brush) && shape_brush.patterned) {
            style.pattern = &shape_brush;
        }
    }

    return style;
}

/* Every pixel a shape can reach: its box, a line's from start to end, and its pen around it. */
static RECT reach_of(const Shape *shape)
{
    RECT box = {shape->box.left, shape->box.top, shape->box.right, shape->box.bottom};

    return gui_rect_around(box, shape->style.pen_width + 2U);
}

/*
 * What is visible of the DC's window at this moment, as every drawing call
 * clips to, and what its clip allows of it; of that, only what the shape can
 * reach, so that the pointer stays and the screen is sent no more (ADR-780).
 */
static void draw(const GuiDc *dc, const Shape *shape)
{
    GfxSurface *surface = user32_dc_surface(dc);
    RECT reach = reach_of(shape);
    GuiRegion visible;
    User32Parts parts;
    const GuiRegion *part;

    user32_dc_drawing(dc, reach);
    if (surface == NULL || !user32_dc_visible(dc, reach, &visible)) {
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
            case ShapePolygons:
                gfx_draw_polygons(surface, &limit, shape->points, polygon_counts, shape->count,
                                  &shape->style);
                break;
            case ShapePolyline:
                gfx_draw_polyline(surface, &limit, shape->points, shape->count, &shape->style);
                break;
            case ShapeArc:
                gfx_draw_arc(surface, &limit, shape->box, shape->points[0], shape->points[1],
                             &shape->style);
                break;
            case ShapePie:
                gfx_draw_pie(surface, &limit, shape->box, shape->points[0], shape->points[1],
                             &shape->style);
                break;
            }
        }
    }
    user32_dc_end(dc, &visible, reach);
}

/*
 * A shape drawn, or, with a path open, its @p count points added to the path
 * and nothing drawn; a shape with none adds nothing either (Q119PTH).
 */
static bool draw_or_add(GuiDc *dc, const Shape *shape, const GfxPoint *points, uint32_t count,
                        gui_path_join_t join)
{
    if (gdi32_path_open(dc)) {
        return count == 0 || gdi32_path_add(dc, points, count, join);
    }
    if (shape->kind != ShapeLine || shape->style.pen_width != 0) {
        draw(dc, shape);
    }

    return true;
}

/* The position moves to the end even when the pen draws nothing. */
BOOL WINAPI g32_LineTo(DWORD hdc, LONG nXEnd, LONG nYEnd)
{
    const uint32_t end[] = {(uint32_t) nYEnd, (uint32_t) nXEnd};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_LINETO, end, 2, &recorded)) {
        return recorded;
    }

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

        GfxPoint ends[2] = {{shape.box.left, shape.box.top}, {shape.box.right, shape.box.bottom}};

        if (draw_or_add(dc, &shape, ends, 2, GuiPathJoined)) {
            dc->position_x = nXEnd;
            dc->position_y = nYEnd;
            drawn = TRUE;
        }
    }

    gui_gateway_leave(&call);

    return drawn;
}

static BOOL draw_box(shape_kind_t kind, DWORD hdc, LONG left, LONG top, LONG right, LONG bottom)
{
    const uint32_t box[] = {(uint32_t) bottom, (uint32_t) right, (uint32_t) top, (uint32_t) left};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, kind == ShapeRectangle ? META_RECTANGLE : META_ELLIPSE, box, 4,
                              &recorded)) {
        return recorded;
    }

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

        drawn = draw_or_add(dc, &shape, NULL, 0, GuiPathOpen) ? TRUE : FALSE;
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

/* An ellipse's rules, its corners an ellipse of nWidth by nHeight (ADR-250, ADR-812). */
BOOL WINAPI g32_RoundRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                          LONG nBottomRect, LONG nWidth, LONG nHeight)
{
    const uint32_t box[] = {(uint32_t) nHeight,    (uint32_t) nWidth,   (uint32_t) nBottomRect,
                            (uint32_t) nRightRect, (uint32_t) nTopRect, (uint32_t) nLeftRect};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_ROUNDRECT, box, 6, &recorded)) {
        return recorded;
    }

    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !dc->information) {
        GfxPoint corner[1] = {{gui_axis_device_length(&dc->mapping.x, nWidth),
                               gui_axis_device_length(&dc->mapping.y, nHeight)}};
        Shape shape = {ShapeRoundRect,
                       gfx_rect(gui_dc_screen_x(dc, nLeftRect), gui_dc_screen_y(dc, nTopRect),
                                gui_dc_screen_x(dc, nRightRect), gui_dc_screen_y(dc, nBottomRect)),
                       style_of(dc), corner, 1};

        drawn = draw_or_add(dc, &shape, NULL, 0, GuiPathOpen) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * The first @p count points of polygon_given drawn, as so many polygons
 * unless that is 0, or added to the open path, joined to it when they come
 * from the position.
 */
static bool draw_given(shape_kind_t kind, GuiDc *dc, uint32_t count, uint32_t polygons,
                       bool from_position)
{
    for (uint32_t index = 0; index < count; index++) {
        polygon_points[index].x = gui_dc_screen_x(dc, polygon_given[index].x);
        polygon_points[index].y = gui_dc_screen_y(dc, polygon_given[index].y);
    }

    if (polygons != 0 && gdi32_path_open(dc)) {
        uint32_t first = 0;

        for (uint32_t index = 0; index < polygons; index++) {
            if (!gdi32_path_add(dc, &polygon_points[first], polygon_counts[index], GuiPathClosed)) {
                return false;
            }
            first += polygon_counts[index];
        }

        return true;
    }

    Shape shape = {kind, box_of(polygon_points, count), style_of(dc), polygon_points,
                   polygons != 0 ? polygons : count};

    return draw_or_add(dc, &shape, polygon_points, count,
                       from_position          ? GuiPathJoined
                       : kind == ShapePolygon ? GuiPathClosed
                                              : GuiPathOpen);
}

/*
 * Points read before anything is drawn, from the DC's position first when
 * @p from_position: fewer than two, more than GFX_POLYGON_MAX_POINTS, or
 * points it cannot read draw nothing and answer FALSE (PROVISIONAL).
 */
static BOOL draw_points(shape_kind_t kind, DWORD hdc, const POINT *lpPoints, LONG nCount,
                        bool from_position)
{
    BOOL recorded;

    if (!from_position &&
        gdi32_metafile_points(hdc, kind == ShapePolygon ? META_POLYGON : META_POLYLINE, lpPoints,
                              nCount, &recorded)) {
        return recorded;
    }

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
        drawn = draw_given(kind, dc, count, 0, from_position) ? TRUE : FALSE;
        if (from_position && drawn) {
            dc->position_x = polygon_given[count - 1U].x;
            dc->position_y = polygon_given[count - 1U].y;
        }
    }

    gui_gateway_leave(&call);

    return drawn;
}

/*
 * How many points polygon_counts asks for, or 0 when a polygon has fewer
 * than two or they are more than can be drawn.
 */
static uint32_t points_of(uint32_t polygons)
{
    uint32_t total = 0;

    for (uint32_t index = 0; index < polygons; index++) {
        if (polygon_counts[index] < 2U || polygon_counts[index] > GFX_POLYGON_MAX_POINTS - total) {
            return 0;
        }
        total += polygon_counts[index];
    }

    return total;
}

/* Several polygons filled as one shape. What is refused is as Polygon's (PROVISIONAL). */
BOOL WINAPI g32_PolyPolygon(DWORD hdc, const POINT *lpPoints, const LONG *lpPolyCounts, LONG nCount)
{
    GuiCall call;
    BOOL drawn = FALSE;
    uint32_t polygons = nCount < 1 ? 0 : (uint32_t) nCount;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t total =
        polygons != 0 && polygons <= POLYGONS_MOST &&
                process_copy_in(polygon_counts, lpPolyCounts, polygons * sizeof(polygon_counts[0]))
            ? points_of(polygons)
            : 0;

    if (dc != NULL && !dc->information && total != 0 &&
        process_copy_in(polygon_given, lpPoints, total * sizeof(POINT))) {
        drawn = draw_given(ShapePolygons, dc, total, polygons, false) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

/* @p count signed words of a metafile's record, each made 32 bits. */
static bool read_words(uint32_t address, uint32_t count, LONG *out)
{
    int16_t chunk[64];

    for (uint32_t done = 0; done < count; done += 64U) {
        uint32_t some = count - done < 64U ? count - done : 64U;

        if (!process_copy_in(chunk, (const void *) (uintptr_t) (address + 2U * done), 2U * some)) {
            return false;
        }
        for (uint32_t index = 0; index < some; index++) {
            out[done + index] = chunk[index];
        }
    }

    return true;
}

BOOL gdi32_play_points(DWORD hdc, bool closed, uint32_t counts, uint32_t polygons, uint32_t points,
                       uint32_t room)
{
    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t total = polygons != 0 && polygons <= POLYGONS_MOST &&
                             read_words(counts, polygons, (LONG *) polygon_counts)
                         ? points_of(polygons)
                         : 0;

    if (dc != NULL && !dc->information && total != 0 && 4U * total <= room &&
        read_words(points, 2U * total, &polygon_given[0].x)) {
        drawn = draw_given(closed ? ShapePolygons : ShapePolyline, dc, total, closed ? polygons : 0,
                           false)
                    ? TRUE
                    : FALSE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_Polygon(DWORD hdc, const POINT *lpPoints, LONG nCount)
{
    return draw_points(ShapePolygon, hdc, lpPoints, nCount, false);
}

/*
 * The curves through the points, each from the end of the one before by two
 * control points to its own end, as the lines through the ends of its pieces
 * (Q100GDI's twelve curves).
 */
static uint32_t flatten(const POINT *given, uint32_t count, GfxPoint *points, uint32_t capacity)
{
    uint32_t total = 0;

    if (count == 0 || capacity == 0) {
        return 0;
    }
    points[total++] = (GfxPoint) {given[0].x, given[0].y};
    for (uint32_t index = 0; index + 3U < count; index += 3U) {
        GfxPoint curve[4];

        for (uint32_t corner = 0; corner < 4; corner++) {
            curve[corner] = (GfxPoint) {given[index + corner].x, given[index + corner].y};
        }
        total += gfx_bezier_points(curve, points + total, capacity - total);
    }

    return total;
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

        POINT last = polygon_given[count - 1U];

        for (uint32_t index = 0; index < count; index++) {
            polygon_given[index].x = gui_dc_screen_x(dc, polygon_given[index].x);
            polygon_given[index].y = gui_dc_screen_y(dc, polygon_given[index].y);
        }

        uint32_t flat = flatten(polygon_given, count, polygon_points, GFX_POLYGON_MAX_POINTS);

        if (flat >= 2) {
            Shape shape = {ShapePolyline, box_of(polygon_points, flat), style_of(dc),
                           polygon_points, flat};

            drawn = draw_or_add(dc, &shape, polygon_points, flat,
                                from_position ? GuiPathJoined : GuiPathOpen)
                        ? TRUE
                        : FALSE;
        } else {
            drawn = TRUE;
        }
        if (from_position && drawn) {
            dc->position_x = last.x;
            dc->position_y = last.y;
        }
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

/* ExtFloodFill's two kinds. */
#define FLOODFILLSURFACE 1U

/* The seeds a fill makes room for first, four bytes each; it makes more as it needs them. */
#define FLOOD_SEEDS_FIRST 64U

/* A pixel the walk is to start a run from. */
typedef struct FloodSeed
{
    int16_t x;
    int16_t y;
} FloodSeed;

/* What a fill reads and keeps, for one call. */
typedef struct Flood
{
    const GuiDc *dc;
    GfxSurface *surface;
    const GuiRegion *visible;
    uint32_t colour;
    bool surface_kind;
    uint8_t *taken;
    PhysAllocator *allocator;
    PhysRange seeds_range;
    FloodSeed *seeds;
    uint32_t seed_count;
    uint32_t seed_room;
    int32_t top;
    int32_t bottom;
} Flood;

static bool visible_at(const GuiRegion *visible, int32_t x, int32_t y)
{
    for (uint32_t index = 0; index < visible->count; index++) {
        RECT rect = visible->rects[index];

        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
            return true;
        }
    }

    return false;
}

/* A pixel the fill takes: visible, inside the clip, not taken yet, and the colour it fills. */
static bool flood_takes(const Flood *flood, int32_t x, int32_t y)
{
    if (x < 0 || y < 0 || (uint32_t) x >= flood->surface->width ||
        (uint32_t) y >= flood->surface->height) {
        return false;
    }

    uint32_t bit = (uint32_t) y * flood->surface->width + (uint32_t) x;

    if ((flood->taken[bit / 8U] & (1U << (bit % 8U))) != 0 || !visible_at(flood->visible, x, y) ||
        !user32_dc_clip_holds(flood->dc, x, y)) {
        return false;
    }

    uint32_t pixel = gfx_surface_row(flood->surface, (uint32_t) y)[x];

    return flood->surface_kind ? pixel == flood->colour : pixel != flood->colour;
}

static bool flood_taken(const Flood *flood, int32_t x, int32_t y)
{
    uint32_t bit = (uint32_t) y * flood->surface->width + (uint32_t) x;

    return (flood->taken[bit / 8U] & (1U << (bit % 8U))) != 0;
}

static void flood_take(Flood *flood, int32_t x, int32_t y)
{
    uint32_t bit = (uint32_t) y * flood->surface->width + (uint32_t) x;

    flood->taken[bit / 8U] |= (uint8_t) (1U << (bit % 8U));
}

/*
 * A seed kept for the walk, with room made for it when there is none left:
 * a fill never drops one, as Windows 95 reaches every pixel connected to
 * the start. Only memory running out stops it.
 */
static bool flood_wait(Flood *flood, int32_t x, int32_t y)
{
    if (flood->seed_count == flood->seed_room) {
        PhysRange larger;
        uint32_t room = flood->seed_room * 2U;

        if (phys_allocate_aligned_range(flood->allocator, room * sizeof(FloodSeed), PHYS_FRAME_SIZE,
                                        &larger) != PhysOk) {
            return false;
        }

        FloodSeed *seeds = phys_to_virt(larger.base);

        memcpy(seeds, flood->seeds, flood->seed_count * sizeof(FloodSeed));
        phys_release_range(flood->allocator, flood->seeds_range);
        flood->seeds_range = larger;
        flood->seeds = seeds;
        flood->seed_room = room;
    }
    flood->seeds[flood->seed_count++] = (FloodSeed) {(int16_t) x, (int16_t) y};

    return true;
}

/* One seed for each stretch of row @p y between @p left and @p right the fill would take. */
static bool flood_seed_row(Flood *flood, int32_t left, int32_t right, int32_t y)
{
    bool inside = false;

    for (int32_t at = left; at <= right; at++) {
        bool takes = flood_takes(flood, at, y);

        if (takes && !inside && !flood_wait(flood, at, y)) {
            return false;
        }
        inside = takes;
    }

    return true;
}

/*
 * The four-connected runs of the colour from the start, row by row: each
 * run taken whole, then one seed for each stretch above and below it that
 * the fill would take. A seed for every pixel, as here before, filled any
 * store within a few rows of a wide fill; past it the walk lost the runs
 * beyond the first of a row, and Paint's fill left white whatever lay to
 * the right of a line.
 */
static bool flood_walk(Flood *flood, int32_t x, int32_t y)
{
    if (!flood_wait(flood, x, y)) {
        return false;
    }
    while (flood->seed_count > 0) {
        FloodSeed seed = flood->seeds[--flood->seed_count];

        if (!flood_takes(flood, seed.x, seed.y)) {
            continue;
        }

        int32_t left = seed.x;
        int32_t right = seed.x;

        while (flood_takes(flood, left - 1, seed.y)) {
            left--;
        }
        while (flood_takes(flood, right + 1, seed.y)) {
            right++;
        }
        for (int32_t at = left; at <= right; at++) {
            flood_take(flood, at, seed.y);
        }
        flood->top = seed.y < flood->top ? seed.y : flood->top;
        flood->bottom = seed.y > flood->bottom ? seed.y : flood->bottom;
        if (!flood_seed_row(flood, left, right, seed.y - 1) ||
            !flood_seed_row(flood, left, right, seed.y + 1)) {
            return false;
        }
    }

    return true;
}

/* Every run the walk took, brushed: the taken pixels read back row by row. */
static void flood_paint(GuiDc *dc, const Flood *flood)
{
    int32_t width = (int32_t) flood->surface->width;

    for (int32_t y = flood->top; y <= flood->bottom; y++) {
        int32_t x = 0;

        while (x < width) {
            if (!flood_taken(flood, x, y)) {
                x++;
                continue;
            }

            int32_t left = x;

            while (x < width && flood_taken(flood, x, y)) {
                x++;
            }
            gdi32_fill_with_brush(dc, (RECT) {left, y, x, y + 1}, dc->brush);
        }
    }
}

/*
 * The colour's four-connected pixels from the start (FLOODFILLSURFACE), or
 * every pixel out to the colour (FLOODFILLBORDER), as they are on the DC's
 * surface where the DC can draw, then brushed with the DC's brush as
 * PATCOPY (ADR-250, PROVISIONAL: Q100GDI). A start the DC cannot
 * draw on, or that is (SURFACE) not or (BORDER) already the colour, answers
 * FALSE and fills nothing; so does a fill the memory for its seeds runs out
 * under (PROVISIONAL). One that a metafile keeps answers FALSE too (Q121MFR).
 */
BOOL WINAPI g32_ExtFloodFill(DWORD hdc, LONG nXStart, LONG nYStart, DWORD crColor, DWORD fuFillType)
{
    const uint32_t fill[] = {fuFillType, crColor, crColor >> 16, (uint32_t) nYStart,
                             (uint32_t) nXStart};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_EXTFLOODFILL, fill, 5, &recorded)) {
        return FALSE;
    }

    GuiCall call;
    BOOL filled = FALSE;
    VmSpace *space = process_space();

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = dc != NULL && !dc->information ? user32_dc_surface(dc) : NULL;
    GuiRegion visible;
    PhysRange taken_range = {0, 0};

    if (surface != NULL && space != NULL && fuFillType <= FLOODFILLSURFACE &&
        user32_dc_visible(dc, dc->clip, &visible)) {
        uint32_t bits = (surface->width * surface->height + 7U) / 8U;
        Flood flood = {
            .dc = dc,
            .surface = surface,
            .visible = &visible,
            .colour = gfx_surface_pack(surface, gdi32_dc_color(dc, crColor)),
            .surface_kind = fuFillType == FLOODFILLSURFACE,
            .allocator = space->allocator,
            .seed_room = FLOOD_SEEDS_FIRST,
            .top = (int32_t) surface->height,
            .bottom = -1,
        };
        int32_t x = gui_dc_screen_x(dc, nXStart);
        int32_t y = gui_dc_screen_y(dc, nYStart);

        bool have_taken = phys_allocate_aligned_range(space->allocator, bits, PHYS_FRAME_SIZE,
                                                      &taken_range) == PhysOk;
        bool have_seeds = have_taken && phys_allocate_aligned_range(
                                            space->allocator, FLOOD_SEEDS_FIRST * sizeof(FloodSeed),
                                            PHYS_FRAME_SIZE, &flood.seeds_range) == PhysOk;

        if (have_seeds) {
            flood.taken = phys_to_virt(taken_range.base);
            flood.seeds = phys_to_virt(flood.seeds_range.base);
            memset(flood.taken, 0, bits);

            user32_bitmap_hold(dc->memory ? dc->bitmap : 0U);
            user32_dc_read_begin(dc, &visible);

            bool walked = flood_takes(&flood, x, y) && flood_walk(&flood, x, y);

            user32_dc_read_end(dc);
            if (walked) {
                flood_paint(dc, &flood);
                filled = TRUE;
            }
            user32_bitmap_release();
            phys_release_range(space->allocator, flood.seeds_range);
            phys_release_range(space->allocator, taken_range);
        } else if (have_taken) {
            phys_release_range(space->allocator, taken_range);
        }
    }

    gui_gateway_leave(&call);

    return filled;
}

/* Arc's and Pie's: the part of an ellipse between two radials, the DC's way round. */
static BOOL draw_radial_shape(DWORD hdc, uint32_t kind, RECT rect, POINT start, POINT end)
{
    const uint32_t arc[] = {(uint32_t) end.y,    (uint32_t) end.x,       (uint32_t) start.y,
                            (uint32_t) start.x,  (uint32_t) rect.bottom, (uint32_t) rect.right,
                            (uint32_t) rect.top, (uint32_t) rect.left};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, kind == ShapePie ? META_PIE : META_ARC, arc, 8, &recorded)) {
        return recorded;
    }

    GuiCall call;
    BOOL drawn = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && !dc->information) {
        GfxPoint from = {gui_dc_screen_x(dc, start.x), gui_dc_screen_y(dc, start.y)};
        GfxPoint to = {gui_dc_screen_x(dc, end.x), gui_dc_screen_y(dc, end.y)};
        bool clockwise = dc->arc_direction == GUI_AD_CLOCKWISE;
        GfxPoint radials[2] = {clockwise ? to : from, clockwise ? from : to};
        Shape shape = {kind,
                       gfx_rect(gui_dc_screen_x(dc, rect.left), gui_dc_screen_y(dc, rect.top),
                                gui_dc_screen_x(dc, rect.right), gui_dc_screen_y(dc, rect.bottom)),
                       style_of(dc), radials, 2};

        drawn = draw_or_add(dc, &shape, NULL, 0, GuiPathOpen) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return drawn;
}

BOOL WINAPI g32_Arc(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                    LONG nXStartArc, LONG nYStartArc, LONG nXEndArc, LONG nYEndArc)
{
    return draw_radial_shape(hdc, ShapeArc, (RECT) {nLeftRect, nTopRect, nRightRect, nBottomRect},
                             (POINT) {nXStartArc, nYStartArc}, (POINT) {nXEndArc, nYEndArc});
}

/* The position stays where it is, and an empty box answers TRUE too (Q119GDI pie). */
BOOL WINAPI g32_Pie(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect,
                    LONG nXRadial1, LONG nYRadial1, LONG nXRadial2, LONG nYRadial2)
{
    return draw_radial_shape(hdc, ShapePie, (RECT) {nLeftRect, nTopRect, nRightRect, nBottomRect},
                             (POINT) {nXRadial1, nYRadial1}, (POINT) {nXRadial2, nYRadial2});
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
