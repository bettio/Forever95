/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 * Copyright 1993, 1994 Alexandre Julliard (functions marked "From Wine")
 * Copyright 2002 Bill Medland (functions marked "From Wine")
 *
 * SPDX-License-Identifier: LGPL-2.1-or-later
 *
 * Everything except the functions marked "From Wine" may also be used under
 * Apache-2.0.
 */

#include "user32.h"

#include "draw.h"
#include "font.h"
#include "gdi32.h"
#include "gdi32_internal.h"
#include "gui_draw_text.h"
#include "gui_edge.h"
#include "gui_frame.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_metrics.h"
#include "gui_paint.h"
#include "irq.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

bool user32_brush_color(const GuiDc *dc, uint32_t brush, GfxColor *color_out)
{
    GuiGdiObject object;

    if (gui_brush_color(brush, color_out)) {
        return true;
    }
    if (!gui_gdi_find(&user32_desktop()->gdi, brush, &object) || object.kind != GuiGdiBrush ||
        !object.visible) {
        return false;
    }

    *color_out = gdi32_drawn_color(dc, object.color);

    return true;
}

/*
 * A hollow brush fills nothing: an edit its parent answers so shows what
 * lies under it, as Paint's text tool asks for transparent text (Q100EDIT,
 * s1 and m1).
 */
User32Fill user32_control_fill(uint32_t hdc, uint32_t brush, uint32_t system_index)
{
    const GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);
    User32Fill fill = {gui_system_color(system_index), false};
    GuiGdiObject object;

    if (user32_brush_color(dc, brush, &fill.color)) {
        return fill;
    }
    fill.hollow = gui_gdi_find(&user32_desktop()->gdi, brush, &object) &&
                  object.kind == GuiGdiBrush && !object.visible;

    return fill;
}

/* Every piece of what is visible of the DC's window, in screen coordinates, filled. */
static void fill_screen(const GuiDc *dc, RECT area, GfxColor color)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiRegion visible;
    User32Parts parts;
    const GuiRegion *part;

    user32_dc_drawing(dc, area);
    if (surface == NULL || !user32_dc_visible(dc, area, &visible)) {
        return;
    }

    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t index = 0; index < part->count; index++) {
            RECT piece = part->rects[index];
            GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

            gfx_fill_rect(surface, &limit, gfx_rect(area.left, area.top, area.right, area.bottom),
                          color);
        }
    }
    user32_dc_end(dc, &visible, area);
}

/*
 * A hatch or pattern brush a program made, which a fill lays as PatBlt would,
 * and on a monochrome bitmap a solid one too, which is laid there as a
 * pattern of black and white (Paint's black-and-white colour box, PA35).
 */
static bool patterned(const GuiDc *dc, DWORD brush)
{
    GuiGdiObject object;

    if (!gui_gdi_find(&user32_desktop()->gdi, brush, &object) || object.kind != GuiGdiBrush ||
        object.pattern) {
        return false;
    }

    return object.style == GUI_BS_HATCHED || object.pattern_bitmap != 0 ||
           (object.visible && gdi32_holds_mono(dc));
}

/*
 * The brush is a handle or a system colour index plus one. A NULL brush
 * fills with the DC's own, as Windows 95 painted it white with a new DC's
 * (Q19DRAW, PROVISIONAL). Windows 95's answers are nonzero numbers of no
 * evident meaning; this one is 1. A rectangle that the DC's mapping turns
 * round is filled as any other (Q119MDR fills); so is one the program gives
 * backwards (PROVISIONAL).
 */
LONG WINAPI u32_FillRect(DWORD hDC, const RECT *lprc, DWORD hbr)
{
    GuiCall call;
    LONG filled = 0;
    RECT rect;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hDC);

    if (dc != NULL && process_copy_in(&rect, lprc, sizeof(rect))) {
        DWORD brush = hbr != 0 ? hbr : dc->brush;
        RECT area = gui_dc_screen_area(dc, rect);
        GfxColor color;

        if (patterned(dc, brush)) {
            gdi32_fill_with_brush(dc, area, brush);
        } else if (user32_brush_color(dc, brush, &color)) {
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
 * the DC's window, and the rectangle as the drawing moved it written back in
 * the DC's coordinates. It is drawn in screen coordinates, but in the DC's own
 * where its mapping scales.
 */
static BOOL draw_shape(shape_kind_t kind, DWORD hdc, RECT *lprc, uint32_t first, uint32_t second)
{
    GuiCall call;
    BOOL drawn = FALSE;
    RECT rect;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    GfxSurface *surface = dc != NULL ? user32_dc_surface(dc) : NULL;
    GuiRegion visible;

    if (dc != NULL && process_copy_in(&rect, lprc, sizeof(rect))) {
        bool scales = gui_dc_scales(dc);
        RECT screen = gui_dc_screen_rect(dc, rect);
        RECT given = scales ? rect : screen;
        RECT reach = scales ? gui_dc_screen_area(dc, gui_edge_reach(rect)) : gui_edge_reach(screen);
        RECT moved = given;
        GuiEdgePlace place = {surface, NULL, scales ? dc : NULL};

        user32_dc_drawing(dc, scales ? reach : screen);

        bool shown =
            surface != NULL && user32_dc_visible(dc, reach, &visible) && visible.count != 0;

        bool worked = false;

        if (shown) {
            User32Parts parts;
            const GuiRegion *part;

            user32_dc_begin(dc, &visible);
            user32_parts_begin(&parts, dc, &visible);
            while ((part = user32_parts_next(&parts)) != NULL) {
                for (uint32_t index = 0; index < part->count; index++) {
                    RECT piece = part->rects[index];
                    GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

                    moved = given;
                    place.clip = &limit;
                    drawn = kind == ShapeEdge
                                ? gui_edge_draw_at(&place, &moved, first, second)
                                : gui_edge_frame_control_at(&place, &moved, first, second);
                    worked = true;
                }
            }
            user32_dc_end(dc, &visible, reach);
        }
        /* With nothing drawn the figure is still worked out, for its answer and rectangle. */
        if (!worked) {
            place.surface = NULL;
            moved = given;
            drawn = kind == ShapeEdge ? gui_edge_draw_at(&place, &moved, first, second)
                                      : gui_edge_frame_control_at(&place, &moved, first, second);
        }

        if (!gui_rect_equal(moved, given)) {
            RECT back = scales ? moved : gui_dc_logical_rect(dc, moved);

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

/* The next stop after @p position, measured from the origin; the list box's tabs too. */
LONG user32_next_text_tab(LONG position, const LONG *stops, uint32_t count, LONG cell)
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
 * The face a DC of the caller's draws in and how the DC maps it, for
 * TabbedTextOutA, which has no call of its own.
 */
static bool dc_face(DWORD hdc, GfxFace *face_out, GuiFontRequest *request_out,
                    GuiMapping *mapping_out)
{
    GuiCall call;
    bool found = false;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        gdi32_dc_face(dc, face_out, request_out);
        *mapping_out = dc->mapping;
        found = true;
    }

    gui_gateway_leave(&call);

    return found;
}

/*
 * The text is drawn a run at a time with TextOutA, each tab sending the next
 * run to the next stop. With no stops, one falls every eight average widths
 * of the DC's face, as Win32 documents; with one, every that many pixels;
 * with more, at each in turn, measured from nTabOrigin, and past the last as
 * if there were none (PROVISIONAL: not measured). The answer is the extent:
 * the width in the low word, the face's height in the high. In a DC that
 * scales, all of it is in the DC's units (PROVISIONAL).
 */
static DWORD tabbed_text(DWORD hDC, LONG X, LONG Y, const char *lpString, LONG nCount,
                         LONG nTabPositions, const LONG *lpnTabStopPositions, LONG nTabOrigin,
                         bool draws);

DWORD WINAPI u32_TabbedTextOutA(DWORD hDC, LONG X, LONG Y, const char *lpString, LONG nCount,
                                LONG nTabPositions, const LONG *lpnTabStopPositions,
                                LONG nTabOrigin)
{
    return tabbed_text(hDC, X, Y, lpString, nCount, nTabPositions, lpnTabStopPositions, nTabOrigin,
                       true);
}

/* TabbedTextOutA's extent, from the origin, with nothing drawn. */
DWORD WINAPI u32_GetTabbedTextExtentA(DWORD hDC, const char *lpString, LONG nCount,
                                      LONG nTabPositions, const LONG *lpnTabStopPositions)
{
    return tabbed_text(hDC, 0, 0, lpString, nCount, nTabPositions, lpnTabStopPositions, 0, false);
}

static DWORD tabbed_text(DWORD hDC, LONG X, LONG Y, const char *lpString, LONG nCount,
                         LONG nTabPositions, const LONG *lpnTabStopPositions, LONG nTabOrigin,
                         bool draws)
{
    static char text[TABBED_TEXT_LIMIT];
    LONG stops[TABBED_STOP_LIMIT];
    uint32_t length = nCount < 0 ? 0 : (uint32_t) nCount;
    uint32_t count = nTabPositions < 0 ? 0 : (uint32_t) nTabPositions;
    LONG x = X;
    uint32_t start = 0;
    GfxFace face;
    GuiFontRequest request;
    GuiFontMetrics metrics;
    GuiMapping mapping;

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
        (count != 0 && !process_copy_in(stops, lpnTabStopPositions, count * sizeof(stops[0]))) ||
        !dc_face(hDC, &face, &request, &mapping)) {
        return 0;
    }
    gui_font_metrics(&face, &request, &metrics);

    LONG cell = gui_axis_logical_measure(&mapping.x, metrics.average_width);
    uint32_t height = (uint32_t) gui_axis_logical_extent(&mapping.y, metrics.height);

    cell = cell > 0 ? cell : 1;

    for (uint32_t index = 0; index <= length; index++) {
        if (index != length && text[index] != '\t') {
            continue;
        }
        if (draws && index > start &&
            g32_TextOutA(hDC, x, Y, lpString + start, (LONG) (index - start)) == FALSE) {
            return 0;
        }
        x += gui_axis_logical_extent(&mapping.x,
                                     gfx_text_width(&face, text + start, index - start, NULL));
        if (index != length) {
            x = nTabOrigin + user32_next_text_tab(x - nTabOrigin, stops, count, cell);
        }
        start = index + 1;
    }

    return (height << 16) | ((uint32_t) (x - X) & 0xFFFFU);
}

/* DrawTextA's text and what it is laid out as, one call at a time, off the kernel's stack. */
static char draw_text_in[GUI_DRAW_TEXT_SIZE + 1];
static GuiDrawText draw_text_laid;

/* The width of a run in the face DrawTextA lays its text out in. */
static int32_t face_width(const char *text, uint32_t length, void *context)
{
    return gfx_text_width((const GfxFace *) context, text, length, NULL);
}

/*
 * The width DrawTextA's tabs are counted in: the face's tmAveCharWidth (8
 * tabs of MS Sans Serif 8 are 40 pixels, Windows 95's FreeCell Statistics box
 * in run 4's shot F07), but the System font's 52-letter average, 8, where its
 * tmAveCharWidth says 7 (Q30DRAW tab). PROVISIONAL: the width of an x fits both
 * as well; MS Sans Serif 10 (average 7, x 6) would tell them apart.
 */
static int32_t tab_unit(const GfxFace *face)
{
    return libk_strcasecmp(face->font->face, "System") == 0 ? gui_font_base_width(face)
                                                            : gfx_face_average(face);
}

/* What DrawTextA's layout measures with: the face's widths, height, leading and tab unit. */
static GuiTextMetrics face_metrics(GfxFace *face)
{
    GuiTextMetrics metrics = {face_width, face, gfx_face_height(face),
                              (int32_t) face->font->external_leading * face->scale, tab_unit(face)};

    return metrics;
}

/* A DC's face as its mapping has it. */
typedef struct MappedFace
{
    GfxFace *face;
    const GuiMapping *mapping;
} MappedFace;

/* What an axis makes of an extent it is to be laid out by: below 0 where it runs the other way. */
static int32_t signed_by(const GuiAxis *axis, int32_t extent)
{
    return gui_axis_turned(axis) ? -extent : extent;
}

static int32_t mapped_width(const char *text, uint32_t length, void *context)
{
    const MappedFace *mapped = context;
    const GuiAxis *across = &mapped->mapping->x;

    return signed_by(across,
                     gui_axis_logical_extent(across, face_width(text, length, mapped->face)));
}

/*
 * face_metrics in the units of a DC that scales: DrawTextA lays its text out
 * in them, lines going down by less than 0 where the y axis is turned and
 * DT_CALCRECT's width going the way the x axis does (Q119MTX dt).
 */
static GuiTextMetrics mapped_metrics(MappedFace *mapped)
{
    GuiTextMetrics metrics = face_metrics(mapped->face);
    const GuiAxis *down = &mapped->mapping->y;
    int32_t tab = gui_axis_logical_measure(&mapped->mapping->x, metrics.average_width);

    metrics.width = mapped_width;
    metrics.context = mapped;
    metrics.height = signed_by(down, gui_axis_logical_measure(down, metrics.height));
    metrics.external_leading =
        signed_by(down, gui_axis_logical_measure(down, metrics.external_leading));
    metrics.average_width = signed_by(&mapped->mapping->x, tab > 0 ? tab : 1);

    return metrics;
}

GfxFace user32_font_face(uint32_t font)
{
    GuiGdiObjects *gdi = &user32_desktop()->gdi;
    GuiFontRequest request;

    if (font == 0 || !gui_gdi_font_request(gdi, font, &request)) {
        (void) gui_gdi_font_request(gdi, gui_gdi_stock(GUI_STOCK_SYSTEM_FONT), &request);
    }

    return gui_font_choose(gfx_font_at(0), gfx_font_count(), &request);
}

GfxFace user32_window_face(const GuiWindow *window)
{
    return user32_font_face(window != NULL ? window->font : 0);
}

void user32_set_window_font(uint32_t hwnd, uint32_t font, bool redraw)
{
    GuiWindow *window = user32_window(hwnd);

    if (window == NULL) {
        return;
    }

    window->font = font;
    if (redraw) {
        user32_invalidate(window, window->client, true, false);
    }
}

uint32_t user32_window_font(uint32_t hwnd)
{
    const GuiWindow *window = user32_window(hwnd);

    return window != NULL ? window->font : 0;
}

void user32_dc_select_window_font(uint32_t hdc, const GuiWindow *window)
{
    GuiDc *dc = gui_dc_find(&user32_desktop()->dcs, hdc);

    if (dc != NULL && window != NULL && window->font != 0) {
        dc->font = window->font;
    }
}

/*
 * DrawTextA's text: @p count bytes, or up to the NUL when it is negative, as
 * far as GUI_DRAW_TEXT_SIZE (PROVISIONAL). A string that cannot be read is no
 * text at all.
 */
static bool draw_text_copy_in(const char *text, LONG count, uint32_t *length_out)
{
    if (count >= 0) {
        uint32_t length =
            (uint32_t) count > GUI_DRAW_TEXT_SIZE ? GUI_DRAW_TEXT_SIZE : (uint32_t) count;

        *length_out = length;
        return length == 0 || process_copy_in(draw_text_in, text, length);
    }

    user_access_result_t read = process_user_string(draw_text_in, sizeof(draw_text_in), text);

    if (read == UserAccessTooLong) {
        *length_out = GUI_DRAW_TEXT_SIZE;
        return process_copy_in(draw_text_in, text, GUI_DRAW_TEXT_SIZE);
    }
    *length_out = read == UserAccessOk ? (uint32_t) strlen(draw_text_in) : 0;

    return read == UserAccessOk;
}

/*
 * Where a layout's rectangle has its top left corner: on the surface, or with
 * a DC in the DC's own units, which the layout is in too.
 */
typedef struct LaidPlace
{
    const GuiDc *dc;
    int32_t left;
    int32_t top;
} LaidPlace;

static int32_t laid_x(const LaidPlace *place, int32_t x)
{
    return place->dc != NULL ? gui_dc_screen_x(place->dc, place->left + x) : place->left + x;
}

static int32_t laid_y(const LaidPlace *place, int32_t y)
{
    return place->dc != NULL ? gui_dc_screen_y(place->dc, place->top + y) : place->top + y;
}

/*
 * What DrawTextA's layout made of a text, drawn where @p place says: each run
 * at its place, and the prefixed character's underline the row below the
 * baseline.
 */
static void paint_laid(GfxSurface *surface, const GuiRegion *visible, const GfxFace *face,
                       const GuiDrawText *laid, const LaidPlace *place, GfxColor color,
                       const GfxColor *background)
{
    for (uint32_t index = 0; index < laid->line_count; index++) {
        const GuiDrawTextLine *line = &laid->lines[index];
        int32_t y = laid_y(place, line->y);

        for (uint32_t run = 0; run < line->run_count; run++) {
            const GuiDrawTextRun *piece = &laid->runs[line->first_run + run];

            gui_paint_text_face(surface, visible, laid_x(place, line->x + piece->x), y, face,
                                laid->shown + piece->start, piece->length, NULL, color, background);
        }
        if (line->underline_width != 0) {
            int32_t under_top = y + gfx_face_ascent(face) + 1;
            int32_t from = line->x + line->underline_x;
            RECT under = {laid_x(place, from), under_top,
                          laid_x(place, from + line->underline_width), under_top + 1};

            gui_paint_fill(surface, visible, under, color);
        }
    }
}

/* What DrawTextA laid out, drawn into the DC's visible part, clipped to @p limit. */
static void draw_text_lines(const GuiDc *dc, const GfxFace *face, const GuiDrawText *laid,
                            RECT rect, RECT limit)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiRegion visible;
    const GfxColor *background =
        dc->background_mode == GUI_BK_OPAQUE ? &dc->background_color : NULL;

    user32_dc_drawing(dc, limit);
    if (surface == NULL || !user32_dc_visible(dc, limit, &visible)) {
        return;
    }

    LaidPlace place = {NULL, gui_dc_screen_x(dc, rect.left), gui_dc_screen_y(dc, rect.top)};
    User32Parts parts;
    const GuiRegion *part;

    if (gui_dc_scales(dc)) {
        place = (LaidPlace) {dc, rect.left, rect.top};
    }
    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        paint_laid(surface, part, face, laid, &place, dc->text_color, background);
    }
    user32_dc_end(dc, &visible, limit);
}

/* A control's text and what it is laid out as, apart from DrawTextA's. */
static GuiDrawText label_laid;

RECT user32_text_rect_face(const GfxFace *face, RECT rect, const char *text, uint32_t length,
                           uint32_t format)
{
    GfxFace measured = *face;
    GuiTextMetrics metrics = face_metrics(&measured);

    if (length > GUI_DRAW_TEXT_SIZE) {
        length = GUI_DRAW_TEXT_SIZE;
    }
    gui_draw_text_layout(text, length, format | GUI_DT_CALCRECT, rect, &metrics, &label_laid);

    return label_laid.calc;
}

int32_t user32_text_widest_broken(const GfxFace *face, RECT rect, const char *text, uint32_t length,
                                  uint32_t format)
{
    GfxFace measured = *face;
    GuiTextMetrics metrics = face_metrics(&measured);
    int32_t space = metrics.width(" ", 1, metrics.context);
    int32_t widest = 0;

    if (length > GUI_DRAW_TEXT_SIZE) {
        length = GUI_DRAW_TEXT_SIZE;
    }
    gui_draw_text_layout(text, length, format | GUI_DT_CALCRECT, rect, &metrics, &label_laid);
    for (uint32_t index = 0; index < label_laid.line_count; index++) {
        const GuiDrawTextLine *line = &label_laid.lines[index];
        int32_t width = line->width + (line->broken ? space : 0);

        if (width > widest) {
            widest = width;
        }
    }

    return widest;
}

void user32_draw_text_face(GfxSurface *surface, const GuiRegion *visible, const GfxFace *face,
                           RECT rect, const char *text, uint32_t length, uint32_t format,
                           GfxColor color)
{
    GfxFace measured = *face;
    GuiTextMetrics metrics = face_metrics(&measured);
    const GuiRegion *clip = visible;
    GuiRegion inside;

    if (length > GUI_DRAW_TEXT_SIZE) {
        length = GUI_DRAW_TEXT_SIZE;
    }
    if ((gui_draw_text_flags(format) & GUI_DT_NOCLIP) == 0) {
        gui_region_inside(&inside, visible, rect);
        clip = &inside;
    }
    gui_draw_text_layout(text, length, format, rect, &metrics, &label_laid);
    paint_laid(surface, clip, &measured, &label_laid, &(LaidPlace) {NULL, rect.left, rect.top},
               color, NULL);
}

/*
 * DrawTextA: the text laid out by gui_draw_text in the DC's face, its lines
 * the face's height apart, tabs every eight of its tab unit (tab_unit: 8
 * for the System font, wider than the 7 its tmAveCharWidth says: Q30DRAW
 * tab and tabstop, 64 pixels a tab, 32 for DT_TABSTOP's 4), drawn in the DC's
 * colours and clipped to the rectangle unless DT_NOCLIP; DT_CALCRECT draws
 * nothing and gives the rectangle back, and DT_MODIFYSTRING the text an
 * ellipsis left. DrawTextExA's @p params take the format whole.
 */
static LONG draw_text(DWORD hDC, const char *lpString, LONG nCount, RECT *lpRect, DWORD uFormat,
                      const GuiDrawTextParams *params, uint32_t *drawn_out)
{
    GuiCall call;
    LONG answer = 0;
    RECT rect;
    uint32_t length = 0;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hDC);
    uint32_t flags = params != NULL ? uFormat : gui_draw_text_flags(uFormat);

    *drawn_out = 0;

    /* A count of 0 is answered 1 before anything is looked at (Q30DRAW, count0). */
    if (nCount == 0) {
        answer = dc != NULL ? 1 : 0;
    } else if (dc != NULL && process_copy_in(&rect, lpRect, sizeof(rect)) &&
               draw_text_copy_in(lpString, nCount, &length)) {
        GfxFace face;

        gdi32_dc_face(dc, &face, NULL);

        MappedFace mapped = {&face, &dc->mapping};
        GuiTextMetrics metrics = gui_dc_scales(dc) ? mapped_metrics(&mapped) : face_metrics(&face);

        if (params != NULL) {
            gui_draw_text_layout_ex(draw_text_in, length, uFormat, rect, &metrics, params,
                                    &draw_text_laid);
        } else {
            gui_draw_text_layout(draw_text_in, length, uFormat, rect, &metrics, &draw_text_laid);
        }
        answer = draw_text_laid.answer;
        *drawn_out = draw_text_laid.length_drawn;
        if ((flags & GUI_DT_CALCRECT) != 0) {
            (void) process_copy_out(lpRect, &draw_text_laid.calc, sizeof(draw_text_laid.calc));
        } else {
            RECT screen = gui_dc_screen_rect(dc, rect);

            draw_text_lines(dc, &face, &draw_text_laid, rect,
                            (flags & GUI_DT_NOCLIP) != 0 ? dc->clip
                                                         : gui_rect_intersect(dc->clip, screen));
        }
        if ((flags & GUI_DT_MODIFYSTRING) != 0 && draw_text_laid.ellipsis) {
            draw_text_laid.modified[draw_text_laid.modified_length] = '\0';
            (void) process_copy_out((void *) (uintptr_t) lpString, draw_text_laid.modified,
                                    draw_text_laid.modified_length + 1);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

LONG WINAPI u32_DrawTextA(DWORD hDC, const char *lpString, LONG nCount, RECT *lpRect, DWORD uFormat)
{
    uint32_t drawn;

    return draw_text(hDC, lpString, nCount, lpRect, uFormat, NULL, &drawn);
}

/*
 * DrawTextA with DRAWTEXTPARAMS: DT_TABSTOP's tabs every iTabLength average
 * widths, eight for 0 (PROVISIONAL), the margins inside the rectangle, and
 * uiLengthDrawn the characters laid out (Q43USER, dtx_calc and dtx_draw:
 * all 28 of its text, the answer and the calculated rectangle with its
 * margins). Without the structure, nothing is moved in and nothing written
 * back (PROVISIONAL).
 */
LONG WINAPI u32_DrawTextExA(DWORD hdc, char *lpchText, LONG cchText, RECT *lprc, DWORD dwDTFormat,
                            DRAWTEXTPARAMS *lpDTParams)
{
    DRAWTEXTPARAMS given;
    GuiDrawTextParams params = {0, 0, 0};
    uint32_t drawn;

    if (lpDTParams != NULL) {
        if (!process_copy_in(&given, lpDTParams, sizeof(given))) {
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }
        params.tab_length = given.iTabLength > 0 ? (uint32_t) given.iTabLength : 0;
        params.left_margin = given.iLeftMargin;
        params.right_margin = given.iRightMargin;
    }

    LONG answer = draw_text(hdc, lpchText, cchText, lprc, dwDTFormat, &params, &drawn);

    if (lpDTParams != NULL) {
        given.uiLengthDrawn = drawn;
        (void) process_copy_out(lpDTParams, &given, sizeof(given));
    }

    return answer;
}

/* DrawCaptionTempA's flags, those of the SDK's DrawCaption. */
#define DC_ACTIVE 0x0001U
#define DC_SMALLCAP 0x0002U
#define DC_ICON 0x0004U
#define DC_TEXT 0x0008U
#define DC_INBUTTON 0x0010U
/*
 * Two more change the picture, and the SDK has no name for them: with the first
 * a window is not asked for its title, the text it keeps is drawn; with the
 * second the words are centered (PROVISIONAL).
 */
#define DC_KEPT_TITLE 0x2000U
#define DC_CENTERED 0x4000U
/* As much of a title as is read for it, and how far in its words start. */
#define CAPTION_TITLE_LIMIT 255U
#define CAPTION_WORDS_LEFT 2

/* The words given, or else the window's title as GetWindowTextA reads it, into draw_text_in. */
static uint32_t caption_words(const GuiCall *call, uint32_t hwnd, const char *given, uint32_t flags)
{
    const GuiWindow *window = user32_window(hwnd);
    uint32_t length = 0;

    if (given != NULL) {
        (void) draw_text_copy_in(given, -1, &length);
        return length;
    }
    if (window == NULL) {
        return 0;
    }
    if (window->owner_tid == call->context.tid && (flags & DC_KEPT_TITLE) == 0) {
        user32_ask_title(call, hwnd, CAPTION_TITLE_LIMIT, draw_text_in, CAPTION_TITLE_LIMIT + 1U);
        return (uint32_t) strlen(draw_text_in);
    }

    const char *kept = user32_kept_text(hwnd);

    length = (uint32_t) strlen(kept);
    if (length > CAPTION_TITLE_LIMIT) {
        length = CAPTION_TITLE_LIMIT;
    }
    memcpy(draw_text_in, kept, length);

    return length;
}

/*
 * A caption's ground, laid in the DC: its colour, or on a button the face's;
 * a pushed button's is the halftone in face and highlight, the face where
 * x + y is even.
 */
static void fill_caption(GuiDc *dc, RECT rect, uint32_t flags)
{
    bool active = (flags & DC_ACTIVE) != 0;
    uint32_t brush = GUI_HALFTONE_BRUSH;

    if ((flags & DC_INBUTTON) == 0) {
        brush = GUI_SYSTEM_BRUSH(active ? GUI_COLOR_ACTIVECAPTION : GUI_COLOR_INACTIVECAPTION);
    } else if (!active) {
        brush = GUI_SYSTEM_BRUSH(GUI_COLOR_BTNFACE);
    }
    dc->background_color = gui_system_color(GUI_COLOR_BTNFACE);
    dc->text_color = gui_system_color(GUI_COLOR_BTNHIGHLIGHT);
    gdi32_fill_with_brush(dc, gui_dc_screen_area(dc, rect), brush);
}

/* The colour of a caption's words. */
static GfxColor caption_ink(uint32_t flags)
{
    if ((flags & DC_INBUTTON) != 0) {
        return gui_system_color(GUI_COLOR_BTNTEXT);
    }

    return gui_system_color((flags & DC_ACTIVE) != 0 ? GUI_COLOR_CAPTIONTEXT
                                                     : GUI_COLOR_INACTIVECAPTIONTEXT);
}

/* The caption's two parts, in a DC whose colours are the caption's to change. */
static bool draw_caption(GuiDc *dc, RECT rect, uint32_t font, const GfxIconImage *icon,
                         uint32_t length, uint32_t flags)
{
    if (icon != NULL) {
        int32_t height = rect.bottom - rect.top;
        RECT cell = {rect.left, rect.top, rect.left + height, rect.bottom};

        if ((flags & DC_ICON) != 0) {
            int32_t width = gui_metric(GUI_SM_CXSMICON);
            int32_t tall = gui_metric(GUI_SM_CYSMICON);
            int32_t left = cell.left + (height - width) / 2 + 1;
            int32_t top = cell.top + (height - tall) / 2;
            RECT picture = {left, top, left + width, top + tall};

            fill_caption(dc, cell, flags);
            user32_dc_draw_icon(dc, gui_dc_screen_rect(dc, picture), icon,
                                GFX_ICON_DRAW_MASK | GFX_ICON_DRAW_IMAGE, NULL);
        }
        /* A button narrower than it is high has no room beside its icon. */
        rect.left = cell.right < rect.right ? cell.right : rect.right;
    }
    if ((flags & DC_TEXT) == 0) {
        return true;
    }
    fill_caption(dc, rect, flags);
    if (length == 0) {
        return true;
    }

    bool small = (flags & DC_SMALLCAP) != 0;
    bool centered = (flags & DC_CENTERED) != 0;
    GfxFace face = font != 0
                       ? user32_font_face(font)
                       : gui_font_interface_face(small ? GuiFontSmallCaption : GuiFontCaption);
    GuiTextMetrics metrics = face_metrics(&face);
    RECT words = {rect.left + CAPTION_WORDS_LEFT, rect.top, rect.right, rect.bottom};

    gui_draw_text_layout(draw_text_in, length,
                         GUI_DT_SINGLELINE | GUI_DT_VCENTER | GUI_DT_NOPREFIX |
                             GUI_DT_END_ELLIPSIS | (centered ? GUI_DT_CENTER : 0U),
                         words, &metrics, &draw_text_laid);
    dc->text_color = caption_ink(flags);
    dc->background_mode = GUI_BK_TRANSPARENT;
    draw_text_lines(dc, &face, &draw_text_laid, words,
                    gui_rect_intersect(dc->clip, gui_dc_screen_rect(dc, words)));

    return !centered &&
           gfx_text_width(&face, draw_text_in, length, NULL) <= words.right - words.left;
}

/*
 * DrawCaptionTempA, which the SDK does not describe, draws a window's caption
 * and a task's button. What it gives for a button is run 9's to the pixel
 * (A02, A03 and A27); the other rules are PROVISIONAL:
 *
 * - the icon given, or else the one the window's caption shows, stands in a
 *   square as high as the rectangle, in its middle but a pixel right of it.
 *   Without a system menu, or on a dialog's frame that was given none, there
 *   is no icon and no square;
 * - the words, given or else the window's title, start two pixels past the
 *   square, half way down, cut with an ellipsis where they do not fit;
 * - the window is asked for nothing but its title, and that only by its own
 *   thread, so that a taskbar never waits for a program.
 *
 * TRUE when the words fit whole, so that a taskbar knows whose title a tip has
 * to show. A window that is gone draws nothing.
 */
BOOL WINAPI u32_DrawCaptionTempA(DWORD hWnd, DWORD hDC, const RECT *lprc, DWORD hFont, DWORD hIcon,
                                 const char *lpString, DWORD uFlags)
{
    GuiCall call;
    RECT rect;
    bool fits = false;

    gui_gateway_enter(&call, GuiOpDrawCaption);

    uint32_t length = (uFlags & DC_TEXT) != 0 ? caption_words(&call, hWnd, lpString, uFlags) : 0;
    const GuiWindow *window = user32_window(hWnd);
    GuiDc *dc = gdi32_own_dc(&call, hDC);

    if (dc != NULL && (hWnd == 0 || window != NULL) && process_copy_in(&rect, lprc, sizeof(rect))) {
        const GfxIconImage *icon = hIcon != 0 ? user32_icon_image(hIcon) : NULL;
        GfxColor text_color = dc->text_color;
        GfxColor background_color = dc->background_color;
        uint32_t background_mode = dc->background_mode;

        /* The caption's rule, for a window without a caption too: a button has room for an icon. */
        if (hIcon == 0 && window != NULL &&
            gui_frame_has_icon(window->style | WS_CAPTION, user32_caption_ex_style(window))) {
            icon = user32_caption_icon(window);
        }
        fits = draw_caption(dc, rect, hFont, (uFlags & DC_SMALLCAP) == 0 ? icon : NULL, length,
                            uFlags);
        dc->text_color = text_color;
        dc->background_color = background_color;
        dc->background_mode = background_mode;
    }

    gui_gateway_leave(&call);

    return fits ? TRUE : FALSE;
}

/* GrayStringA's raster operations: Wine's, which explain what Windows 95 drew. */
#define ROP_PATCOPY 0x00F00021U
#define ROP_PATTERN_THROUGH_SOURCE 0x00E20746U
#define OBJ_FONT 6U
#define BLACK_BRUSH 4
#define WHITE 0x00FFFFFFU

/* Every other pixel of a mask taken out, so that what is left looks grey. */
static void gray_out(uint32_t bitmap)
{
    GfxSurface surface;

    if (!user32_bitmap_surface(bitmap, &surface)) {
        return;
    }

    irq_window_enter();
    for (uint32_t y = 0; y < surface.height; y++) {
        uint32_t *row = gfx_surface_row(&surface, y);

        for (uint32_t x = (y + 1U) % 2U; x < surface.width; x += 2U) {
            row[x] = 0;
        }
    }
    irq_window_leave();
}

/*
 * GrayStringA as Windows 95 drew it, which Wine's algorithm explains: the
 * text, or whatever the procedure draws, goes white on black into a
 * monochrome memory DC with the DC's font, every other pixel of it is taken
 * out, and what is left is laid on the DC in its brush, the one given or
 * else the DC's own. GetDC's white brush on a white window shows nothing
 * (Q43USER, graystring: TRUE both ways, and not a pixel drawn). Without a
 * size the text's own extent is taken. The procedure is called once, with
 * the memory DC, the data and the count, and its answer is the answer; a
 * count of 0 with data that is not a string reached it as 1 (Q43USER,
 * len=1; PROVISIONAL).
 */
/* From Wine's TEXT_GrayString (user32/text.c), changed November 2026. */
BOOL WINAPI u32_GrayStringA(DWORD hDC, DWORD hBrush, DWORD lpOutputFunc, DWORD lpData, LONG nCount,
                            LONG X, LONG Y, LONG nWidth, LONG nHeight)
{
    GuiCall call;
    BOOL answer = TRUE;
    uint32_t length = 0;
    int32_t width = nWidth;
    int32_t height = nHeight;

    gui_gateway_enter(&call, GuiOpGrayString);

    GuiDc *dc = gdi32_own_dc(&call, hDC);

    if (dc == NULL) {
        gui_gateway_leave(&call);
        return FALSE;
    }

    bool text =
        draw_text_copy_in((const char *) (uintptr_t) lpData, nCount == 0 ? -1 : nCount, &length);

    if (nCount == 0 && lpOutputFunc != 0 && (!text || length == 0)) {
        length = 1;
    }
    if ((width == 0 || height == 0) && lpOutputFunc == 0 && text) {
        GfxFace face;

        gdi32_dc_face(dc, &face, NULL);
        if (width == 0) {
            width = gfx_text_width(&face, draw_text_in, length, NULL) + gfx_face_overhang(&face);
        }
        if (height == 0) {
            height = gfx_face_height(&face);
        }
    }
    if (width <= 0 || height <= 0) {
        gui_gateway_leave(&call);
        return TRUE;
    }

    DWORD memory = g32_CreateCompatibleDC(hDC);
    DWORD mask = g32_CreateBitmap(width, height, 1, 1, NULL);
    DWORD old_bitmap = g32_SelectObject(memory, mask);
    DWORD old_brush = g32_SelectObject(memory, g32_GetStockObject(BLACK_BRUSH));

    g32_PatBlt(memory, 0, 0, width, height, ROP_PATCOPY);
    g32_SelectObject(memory, old_brush);
    g32_SetTextColor(memory, WHITE);
    g32_SetBkColor(memory, 0);

    DWORD old_font = g32_SelectObject(memory, g32_GetCurrentObject(hDC, OBJ_FONT));

    if (lpOutputFunc != 0) {
        uint32_t arguments[3] = {memory, lpData, length};
        uint32_t result = 0;

        if (!gui_gateway_call_procedure(&call, lpOutputFunc, arguments, 3, &result)) {
            process_abort("GrayStringA depth");
        }
        answer = result != 0 ? TRUE : FALSE;
    } else {
        g32_TextOutA(memory, 0, 0, (const char *) (uintptr_t) lpData, (LONG) length);
    }
    g32_SelectObject(memory, old_font);
    gray_out(mask);

    DWORD given = hBrush != 0 ? g32_SelectObject(hDC, hBrush) : 0;
    DWORD ink = g32_SetTextColor(hDC, 0);
    DWORD paper = g32_SetBkColor(hDC, WHITE);

    g32_BitBlt(hDC, X, Y, width, height, memory, 0, 0, ROP_PATTERN_THROUGH_SOURCE);
    g32_SetTextColor(hDC, ink);
    g32_SetBkColor(hDC, paper);
    if (given != 0) {
        g32_SelectObject(hDC, given);
    }

    g32_SelectObject(memory, old_bitmap);
    g32_DeleteObject(mask);
    g32_DeleteDC(memory);

    gui_gateway_leave(&call);

    return answer;
}

typedef enum
{
    OutlineFocus,
    OutlineFrame,
    OutlineInvert
} outline_kind_t;

/* A PatBlt's rectangle: a negative width or height counts back from x or y. */
static RECT pat_rect(int32_t x, int32_t y, int32_t width, int32_t height)
{
    RECT rect = {x, y, x + width, y + height};

    if (width < 0) {
        rect.left = x + width;
        rect.right = x;
    }
    if (height < 0) {
        rect.top = y + height;
        rect.bottom = y;
    }

    return rect;
}

/*
 * The pieces Windows 95 draws an outline as (Q30DRAW, fig_focus, fig_frame,
 * fig_invert): a focus rectangle and a frame are four PatBlts, the top and
 * bottom rows whole and the sides between them, so a rectangle one pixel
 * thin or flat draws its pieces over each other and an empty one draws its
 * sides only; InvertRect is one PatBlt of the whole. A rectangle drawn
 * backwards draws no outline at all, but is inverted all the same.
 */
static uint32_t outline_pieces(outline_kind_t kind, RECT area, RECT pieces[4])
{
    int32_t width = area.right - area.left;
    int32_t height = area.bottom - area.top;

    if (kind == OutlineInvert) {
        pieces[0] = pat_rect(area.left, area.top, width, height);
        return 1;
    }
    if (width < 0 || height < 0) {
        return 0;
    }

    pieces[0] = pat_rect(area.left, area.top, width, 1);
    pieces[1] = pat_rect(area.left, area.bottom - 1, width, 1);
    pieces[2] = pat_rect(area.left, area.top + 1, 1, height - 2);
    pieces[3] = pat_rect(area.right - 1, area.top + 1, 1, height - 2);

    return 4;
}

/*
 * One figure's pieces drawn into each visible piece of the DC's window, in
 * screen coordinates. The focus rectangle's dots fall on the pixels whose
 * x + y is odd counted from the DC's origin, wherever the window is on the
 * screen (Q30DRAW, the _m and _p figures).
 */
static void outline_draw(const GuiDc *dc, outline_kind_t kind, RECT area, const RECT pieces[4],
                         uint32_t count, GfxColor color)
{
    GfxSurface *surface = user32_dc_surface(dc);
    GuiRegion visible;
    uint32_t phase = ((uint32_t) (dc->origin_x + dc->origin_y) + 1U) & 1U;
    RECT reach = {0, 0, 0, 0};

    /* The pieces, not the rectangle: an empty one's sides are outside it. */
    for (uint32_t at = 0; at < count; at++) {
        reach = gui_rect_union(reach, pieces[at]);
    }

    user32_dc_drawing(dc, area);
    if (surface == NULL || count == 0 || !user32_dc_visible(dc, reach, &visible)) {
        return;
    }

    User32Parts parts;
    const GuiRegion *part;

    user32_dc_begin(dc, &visible);
    user32_parts_begin(&parts, dc, &visible);
    while ((part = user32_parts_next(&parts)) != NULL) {
        for (uint32_t index = 0; index < part->count; index++) {
            RECT piece = part->rects[index];
            GfxRect limit = gfx_rect(piece.left, piece.top, piece.right, piece.bottom);

            for (uint32_t at = 0; at < count; at++) {
                GfxRect drawn =
                    gfx_rect(pieces[at].left, pieces[at].top, pieces[at].right, pieces[at].bottom);

                if (kind == OutlineInvert) {
                    gfx_invert_rect(surface, &limit, drawn);
                } else if (kind == OutlineFrame) {
                    gfx_fill_rect(surface, &limit, drawn, color);
                } else {
                    gfx_xor_halftone(surface, &limit, drawn, phase, dc->background_color,
                                     dc->text_color);
                }
            }
        }
    }
    user32_dc_end(dc, &visible, reach);
}

static void outline_screen(const GuiDc *dc, outline_kind_t kind, RECT area, GfxColor color)
{
    RECT pieces[4];
    uint32_t count = outline_pieces(kind, area, pieces);

    outline_draw(dc, kind, area, pieces, count, color);
}

/*
 * A logical rectangle's outline in a DC whose mapping scales: the same pieces,
 * each a unit wide or high and put through the mapping by itself, and none
 * where the mapping turns the rectangle round (Q119MDR fills). PROVISIONAL
 * for one the program gives backwards: its lines are inside it all the same.
 */
static void outline_scaled(const GuiDc *dc, outline_kind_t kind, RECT rect, GfxColor color)
{
    RECT area = gui_dc_screen_rect(dc, rect);
    RECT pieces[4];
    uint32_t count = outline_pieces(kind, area, pieces);

    if (count != 0) {
        (void) outline_pieces(kind, gui_rect_around(rect, 0), pieces);
    }
    for (uint32_t at = 0; at < count; at++) {
        pieces[at] = gui_dc_screen_area(dc, pieces[at]);
    }
    outline_draw(dc, kind, area, pieces, count, color);
}

/*
 * The three outlines a program draws with a rectangle and no pen: a focus
 * rectangle inverts every other pixel of its edge, so drawing it again takes
 * it away; FrameRect paints a one-pixel border in a brush; InvertRect
 * inverts every pixel inside. FrameRect answers its brush, the one it
 * selected back out, and refuses a system colour's index, which FillRect
 * takes (Q30DRAW, sysindex).
 */
static LONG outline(DWORD hDC, const RECT *lprc, outline_kind_t kind, DWORD hbr)
{
    GuiCall call;
    LONG drawn = 0;
    RECT rect;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hDC);
    GfxColor color = 0;
    bool brush =
        kind != OutlineFrame || (hbr > GUI_SYSTEM_COLORS && user32_brush_color(dc, hbr, &color));

    if (dc != NULL && brush && process_copy_in(&rect, lprc, sizeof(rect))) {
        if (gui_dc_scales(dc)) {
            outline_scaled(dc, kind, rect, color);
        } else {
            outline_screen(dc, kind, gui_dc_screen_rect(dc, rect), color);
        }
        drawn = kind == OutlineFrame ? (LONG) hbr : 1;
    }

    gui_gateway_leave(&call);

    return drawn;
}

void user32_invert_screen_rect(const GuiDc *dc, RECT area)
{
    outline_screen(dc, OutlineInvert, area, 0);
}

void user32_draw_focus_rect(const GuiDc *dc, RECT area)
{
    outline_screen(dc, OutlineFocus, area, 0);
}

BOOL WINAPI u32_DrawFocusRect(DWORD hDC, const RECT *lprc)
{
    return outline(hDC, lprc, OutlineFocus, 0) != 0 ? TRUE : FALSE;
}

LONG WINAPI u32_FrameRect(DWORD hDC, const RECT *lprc, DWORD hbr)
{
    return outline(hDC, lprc, OutlineFrame, hbr);
}

BOOL WINAPI u32_InvertRect(DWORD hDC, const RECT *lprc)
{
    return outline(hDC, lprc, OutlineInvert, 0) != 0 ? TRUE : FALSE;
}
