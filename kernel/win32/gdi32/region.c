/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_rgn.h"
#include "process.h"
#include "shape.h"
#include "user32_internal.h"

/*
 * Region objects (Q36RGN region). A region's rectangles are kept by the
 * window system; the object names them. Like every GDI object on Windows
 * 95, a region may be used by any process that has its handle.
 */

/* RectInRegion's answer for a rectangle that meets the region (Q36RGN tests ri). */
#define RECT_IN_REGION_TRUE 15U

/* GetRegionData's header: RGNDATAHEADER, then the rectangles. */
#define RGNDATA_HEADER_SIZE 32U
#define RDH_RECTANGLES 1U

/* The rectangles of a region object, or 0 for a handle that names none. */
static uint32_t region_of(DWORD hrgn)
{
    GuiGdiObject object;

    if (!gui_gdi_find(&user32_desktop()->gdi, hrgn, &object) || object.kind != GuiGdiRegion) {
        return 0;
    }

    return object.region;
}

static DWORD new_region(uint32_t pid, uint32_t *region_out)
{
    uint32_t region = user32_region_new();

    if (region == 0) {
        return 0;
    }

    DWORD handle = gui_gdi_create_region(&user32_desktop()->gdi, pid, region);

    if (handle == 0) {
        user32_region_free(region);
        return 0;
    }
    *region_out = region;

    return handle;
}

static void drop_region(uint32_t pid, DWORD handle)
{
    uint32_t deleting = pid;

    gui_gdi_delete(&user32_desktop()->gdi, handle, false, user32_gdi_freed, &deleting);
}

static DWORD rect_region(const GuiCall *call, RECT rect)
{
    uint32_t region = 0;
    DWORD handle = new_region(call->context.pid, &region);

    if (handle != 0 && !user32_region_set_rect(region, rect)) {
        drop_region(call->context.pid, handle);
        handle = 0;
    }

    return handle;
}

DWORD WINAPI g32_CreateRectRgn(LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect)
{
    GuiCall call;
    RECT rect = {nLeftRect, nTopRect, nRightRect, nBottomRect};

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD handle = rect_region(&call, rect);

    gui_gateway_leave(&call);

    return handle;
}

DWORD WINAPI g32_CreateRectRgnIndirect(const RECT *lprc)
{
    GuiCall call;
    RECT rect;
    DWORD handle = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    if (process_copy_in(&rect, lprc, sizeof(rect))) {
        handle = rect_region(&call, rect);
    }

    gui_gateway_leave(&call);

    return handle;
}

DWORD WINAPI g32_CreateEllipticRgn(LONG nLeftRect, LONG nTopRect, LONG nRightRect, LONG nBottomRect)
{
    GuiCall call;
    RECT box = {nLeftRect, nTopRect, nRightRect, nBottomRect};
    uint32_t region = 0;

    gui_gateway_enter(&call, GuiOpGdiObject);

    DWORD handle = new_region(call.context.pid, &region);

    if (handle != 0 && !user32_region_set_ellipse(region, box)) {
        drop_region(call.context.pid, handle);
        handle = 0;
    }

    gui_gateway_leave(&call);

    return handle;
}

/* A polygon's points as CreatePolygonRgn reads them, kept off the kernel's stack. */
static POINT polygon_given[GFX_POLYGON_MAX_POINTS];
static GfxPoint polygon_points[GFX_POLYGON_MAX_POINTS];

typedef struct PolygonRegion
{
    uint32_t region;
    bool held;
} PolygonRegion;

static void add_run(void *context, int32_t y, int32_t left, int32_t right)
{
    PolygonRegion *building = context;
    RECT run = {left, y, right + 1, y + 1};

    if (building->held && !user32_region_combine_rect(building->region, run, GUI_RGN_OR)) {
        building->held = false;
    }
}

/*
 * The pixels Polygon fills with the points and that fill mode, ALTERNATE or
 * WINDING (any other is ALTERNATE), and nothing of its outline
 * (PROVISIONAL: Q100GDI). Fewer than three points, more than
 * GFX_POLYGON_MAX_POINTS, or points that cannot be read answer 0.
 */
DWORD WINAPI g32_CreatePolygonRgn(const POINT *lppt, LONG cPoints, LONG fnPolyFillMode)
{
    GuiCall call;
    uint32_t count = cPoints < 3 || (uint32_t) cPoints > GFX_POLYGON_MAX_POINTS ? 0 : cPoints;

    if (count == 0 || !process_copy_in(polygon_given, lppt, count * sizeof(POINT))) {
        return 0;
    }
    for (uint32_t index = 0; index < count; index++) {
        polygon_points[index] = (GfxPoint) {polygon_given[index].x, polygon_given[index].y};
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    PolygonRegion building = {0, true};
    DWORD handle = new_region(call.context.pid, &building.region);

    if (handle != 0) {
        gfx_polygon_runs(polygon_points, count, fnPolyFillMode == GUI_WINDING, add_run, &building);
        if (!building.held) {
            drop_region(call.context.pid, handle);
            handle = 0;
        }
    }

    gui_gateway_leave(&call);

    return handle;
}

/* Every rectangle of the region, in the DC's logical units, filled with the brush as PATCOPY. */
BOOL WINAPI g32_FillRgn(DWORD hdc, DWORD hrgn, DWORD hbr)
{
    GuiCall call;
    BOOL filled = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t region = region_of(hrgn);
    const GuiRgn *rgn = region != 0 ? user32_region(region) : NULL;
    GuiGdiObject brush;

    if (dc != NULL && !dc->information && rgn != NULL &&
        gui_gdi_find(&user32_desktop()->gdi, hbr, &brush) && brush.kind == GuiGdiBrush) {
        user32_bitmap_hold(dc->memory ? dc->bitmap : 0U);
        for (uint32_t index = 0; index < rgn->count; index++) {
            gdi32_fill_with_brush(dc, gui_dc_screen_rect(dc, rgn->rects[index]), hbr);
        }
        user32_bitmap_release();
        filled = TRUE;
    }

    gui_gateway_leave(&call);

    return filled;
}

/*
 * Every rectangle of the region, in the DC's logical units, inverted as
 * InvertRect inverts one: RichEdit draws its selection so (PROVISIONAL:
 * Q100TEXT).
 */
BOOL WINAPI g32_InvertRgn(DWORD hdc, DWORD hrgn)
{
    GuiCall call;
    BOOL inverted = FALSE;

    gui_gateway_enter(&call, GuiOpDraw);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t region = region_of(hrgn);
    const GuiRgn *rgn = region != 0 ? user32_region(region) : NULL;

    if (dc != NULL && !dc->information && rgn != NULL) {
        user32_bitmap_hold(dc->memory ? dc->bitmap : 0U);
        for (uint32_t index = 0; index < rgn->count; index++) {
            user32_invert_screen_rect(dc, gui_dc_screen_rect(dc, rgn->rects[index]));
        }
        user32_bitmap_release();
        inverted = TRUE;
    }

    gui_gateway_leave(&call);

    return inverted;
}

/*
 * The region's type, or ERROR: a mode out of range, a source missing (Q36RGN
 * self bad: no second region for RGN_AND), or a result that cannot be held.
 */
LONG WINAPI g32_CombineRgn(DWORD hrgnDest, DWORD hrgnSrc1, DWORD hrgnSrc2, LONG fnCombineMode)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint32_t mode = (uint32_t) fnCombineMode;
    uint32_t out = region_of(hrgnDest);
    uint32_t a = region_of(hrgnSrc1);
    uint32_t b = mode == GUI_RGN_COPY ? a : region_of(hrgnSrc2);

    if (mode >= GUI_RGN_AND && mode <= GUI_RGN_COPY && out != 0 && a != 0 && b != 0 &&
        user32_region_combine(out, a, b, mode)) {
        answer = (LONG) gui_rgn_type(user32_region(out));
    }

    gui_gateway_leave(&call);

    return answer;
}

LONG WINAPI g32_GetRgnBox(DWORD hrgn, RECT *lprc)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiRgn *rgn = user32_region(region_of(hrgn));

    if (rgn != NULL && process_copy_out(lprc, &rgn->box, sizeof(rgn->box))) {
        answer = (LONG) gui_rgn_type(rgn);
    }

    gui_gateway_leave(&call);

    return answer;
}

static void put_u32(uint8_t *out, uint32_t offset, uint32_t value)
{
    out[offset] = (uint8_t) value;
    out[offset + 1U] = (uint8_t) (value >> 8);
    out[offset + 2U] = (uint8_t) (value >> 16);
    out[offset + 3U] = (uint8_t) (value >> 24);
}

/*
 * The size a region's data takes, header and rectangles (Q36RGN size =
 * 32 + 16n); with room for it, the data and the room asked about.
 * PROVISIONAL: what Windows 95 answers for too little room, and its
 * nRgnSize, are unmeasured; this answers 0, and the rectangles' bytes.
 */
DWORD WINAPI g32_GetRegionData(DWORD hrgn, DWORD dwCount, void *lpRgnData)
{
    GuiCall call;
    DWORD answer = 0;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiRgn *rgn = user32_region(region_of(hrgn));

    if (rgn != NULL) {
        uint32_t rects = rgn->count * (uint32_t) sizeof(RECT);
        uint32_t size = RGNDATA_HEADER_SIZE + rects;

        if (lpRgnData == NULL) {
            answer = size;
        } else if (dwCount >= size) {
            uint8_t header[RGNDATA_HEADER_SIZE];

            put_u32(header, 0, RGNDATA_HEADER_SIZE);
            put_u32(header, 4, RDH_RECTANGLES);
            put_u32(header, 8, rgn->count);
            put_u32(header, 12, rects);
            put_u32(header, 16, (uint32_t) rgn->box.left);
            put_u32(header, 20, (uint32_t) rgn->box.top);
            put_u32(header, 24, (uint32_t) rgn->box.right);
            put_u32(header, 28, (uint32_t) rgn->box.bottom);
            if (process_copy_out(lpRgnData, header, sizeof(header)) &&
                (rects == 0 || process_copy_out((uint8_t *) lpRgnData + RGNDATA_HEADER_SIZE,
                                                rgn->rects, rects))) {
                answer = dwCount;
            }
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

BOOL WINAPI g32_PtInRegion(DWORD hrgn, LONG X, LONG Y)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiRgn *rgn = user32_region(region_of(hrgn));
    BOOL inside = rgn != NULL && gui_rgn_contains(rgn, X, Y) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return inside;
}

BOOL WINAPI g32_RectInRegion(DWORD hrgn, const RECT *lprc)
{
    GuiCall call;
    RECT rect;
    BOOL answer = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiRgn *rgn = user32_region(region_of(hrgn));

    if (rgn != NULL && process_copy_in(&rect, lprc, sizeof(rect)) && gui_rgn_overlaps(rgn, rect)) {
        answer = (BOOL) RECT_IN_REGION_TRUE;
    }

    gui_gateway_leave(&call);

    return answer;
}

BOOL WINAPI g32_EqualRgn(DWORD hSrcRgn1, DWORD hSrcRgn2)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiRgn *a = user32_region(region_of(hSrcRgn1));
    const GuiRgn *b = user32_region(region_of(hSrcRgn2));
    BOOL equal = a != NULL && b != NULL && gui_rgn_equal(a, b) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return equal;
}

LONG WINAPI g32_OffsetRgn(DWORD hrgn, LONG nXOffset, LONG nYOffset)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint32_t region = region_of(hrgn);

    if (region != 0) {
        user32_region_offset(region, nXOffset, nYOffset);
        answer = (LONG) gui_rgn_type(user32_region(region));
    }

    gui_gateway_leave(&call);

    return answer;
}

/* PROVISIONAL: Q36RGN only saw that the answer is not 0. */
BOOL WINAPI g32_SetRectRgn(DWORD hrgn, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                           LONG nBottomRect)
{
    GuiCall call;
    RECT rect = {nLeftRect, nTopRect, nRightRect, nBottomRect};

    gui_gateway_enter(&call, GuiOpGdiObject);

    uint32_t region = region_of(hrgn);
    BOOL set = region != 0 && user32_region_set_rect(region, rect) ? TRUE : FALSE;

    gui_gateway_leave(&call);

    return set;
}
