/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_dc.h"
#include "gui_gateway.h"
#include "process.h"
#include "user32_internal.h"

/*
 * The calls that set how a DC maps the points a program gives: its mode, the
 * origins and the extents of its window and its viewport (gui_mapping.h).
 * Every drawing call maps its points through them (gui_dc.h).
 */

static BOOL put_point(POINT *out, int32_t x, int32_t y)
{
    POINT point = {x, y};

    return out == NULL || process_copy_out(out, &point, sizeof(point)) ? TRUE : FALSE;
}

static BOOL put_extents(SIZE *out, GuiExtents extents)
{
    SIZE size = {extents.x, extents.y};

    return out == NULL || process_copy_out(out, &size, sizeof(size)) ? TRUE : FALSE;
}

LONG WINAPI g32_SetMapMode(DWORD hdc, LONG fnMapMode)
{
    GuiCall call;
    const uint32_t mode[] = {(uint32_t) fnMapMode};
    BOOL recorded;
    LONG previous = 0;

    if (gdi32_metafile_record(hdc, META_SETMAPMODE, mode, 1, &recorded)) {
        return recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        LONG held = (LONG) dc->mapping.mode;

        previous = gui_mapping_set_mode(&dc->mapping, (uint32_t) fnMapMode) ? held : 0;
    }

    gui_gateway_leave(&call);

    return previous;
}

LONG WINAPI g32_GetMapMode(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    LONG mode = dc != NULL ? (LONG) dc->mapping.mode : 0;

    gui_gateway_leave(&call);

    return mode;
}

static GuiExtents extents_of(const GuiMapping *mapping, bool window)
{
    return window ? (GuiExtents) {mapping->x.window_extent, mapping->y.window_extent}
                  : (GuiExtents) {mapping->x.viewport_extent, mapping->y.viewport_extent};
}

/* The four numbers of a Scale call: each axis's extent is to be @p times over @p over. */
typedef struct Scale
{
    GuiExtents times;
    GuiExtents over;
} Scale;

/*
 * New extents for the window or the viewport, or those there are by @p scale
 * where there is one; the extents before go to @p lpSize when there is one.
 */
static BOOL set_extents(DWORD hdc, bool window, GuiExtents asked, const Scale *scale, SIZE *lpSize)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GuiMapping mapping = dc->mapping;
        GuiExtents old = {0, 0};
        bool taken = true;

        if (scale != NULL) {
            GuiExtents held = extents_of(&mapping, window);

            asked.x = gui_mapping_scaled_extent(held.x, scale->times.x, scale->over.x);
            asked.y = gui_mapping_scaled_extent(held.y, scale->times.y, scale->over.y);
        }
        if (window) {
            old = gui_mapping_set_window_extents(&mapping, asked);
        } else {
            taken = gui_mapping_set_viewport_extents(&mapping, asked, &old);
        }
        done = taken && put_extents(lpSize, old) ? TRUE : FALSE;
        if (done) {
            dc->mapping = mapping;
        }
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_SetWindowExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETWINDOWEXT, extent, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpSize);
    }

    return set_extents(hdc, true, (GuiExtents) {nXExtent, nYExtent}, NULL, lpSize);
}

BOOL WINAPI g32_SetViewportExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETVIEWPORTEXT, extent, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpSize);
    }

    return set_extents(hdc, false, (GuiExtents) {nXExtent, nYExtent}, NULL, lpSize);
}

/* The origin before goes to @p lpPoint when there is one. */
static BOOL set_origin(DWORD hdc, bool window, bool relative, LONG x, LONG y, POINT *lpPoint)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        GuiMapping *mapping = &dc->mapping;
        int32_t *origin_x = window ? &mapping->x.window_origin : &mapping->x.viewport_origin;
        int32_t *origin_y = window ? &mapping->y.window_origin : &mapping->y.viewport_origin;

        done = put_point(lpPoint, *origin_x, *origin_y);
        if (done) {
            *origin_x = relative ? *origin_x + x : x;
            *origin_y = relative ? *origin_y + y : y;
        }
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_SetWindowOrgEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint)
{
    const uint32_t origin[] = {(uint32_t) Y, (uint32_t) X};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETWINDOWORG, origin, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpPoint);
    }

    return set_origin(hdc, true, false, X, Y, lpPoint);
}

BOOL WINAPI g32_OffsetWindowOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint)
{
    const uint32_t offset[] = {(uint32_t) nYOffset, (uint32_t) nXOffset};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_OFFSETWINDOWORG, offset, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpPoint);
    }

    return set_origin(hdc, true, true, nXOffset, nYOffset, lpPoint);
}

BOOL WINAPI g32_SetViewportOrgEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint)
{
    const uint32_t origin[] = {(uint32_t) Y, (uint32_t) X};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETVIEWPORTORG, origin, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpPoint);
    }

    return set_origin(hdc, false, false, X, Y, lpPoint);
}

BOOL WINAPI g32_GetWindowOrgEx(DWORD hdc, POINT *lpPoint)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && lpPoint != NULL) {
        done = put_point(lpPoint, dc->mapping.x.window_origin, dc->mapping.y.window_origin);
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_GetViewportOrgEx(DWORD hdc, POINT *lpPoint)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && lpPoint != NULL) {
        done = put_point(lpPoint, dc->mapping.x.viewport_origin, dc->mapping.y.viewport_origin);
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_OffsetViewportOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint)
{
    const uint32_t offset[] = {(uint32_t) nYOffset, (uint32_t) nXOffset};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_OFFSETVIEWPORTORG, offset, 2, &recorded)) {
        return gdi32_metafile_told(recorded, lpPoint);
    }

    return set_origin(hdc, false, true, nXOffset, nYOffset, lpPoint);
}

static BOOL get_extents(DWORD hdc, bool window, SIZE *lpSize)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && lpSize != NULL) {
        done = put_extents(lpSize, extents_of(&dc->mapping, window));
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_GetViewportExtEx(DWORD hdc, SIZE *lpSize)
{
    return get_extents(hdc, false, lpSize);
}

BOOL WINAPI g32_GetWindowExtEx(DWORD hdc, SIZE *lpSize)
{
    return get_extents(hdc, true, lpSize);
}

BOOL WINAPI g32_ScaleViewportExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                   SIZE *lpSize)
{
    const Scale scale = {{Xnum, Ynum}, {Xdenom, Ydenom}};
    const uint32_t record[] = {(uint32_t) Ydenom, (uint32_t) Ynum, (uint32_t) Xdenom,
                               (uint32_t) Xnum};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SCALEVIEWPORTEXT, record, 4, &recorded)) {
        return gdi32_metafile_told(recorded, lpSize);
    }

    return set_extents(hdc, false, (GuiExtents) {0, 0}, &scale, lpSize);
}

BOOL WINAPI g32_ScaleWindowExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                 SIZE *lpSize)
{
    const uint32_t record[] = {(uint32_t) Ydenom, (uint32_t) Ynum, (uint32_t) Xdenom,
                               (uint32_t) Xnum};
    const Scale scale = {{Xnum, Ynum}, {Xdenom, Ydenom}};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SCALEWINDOWEXT, record, 4, &recorded)) {
        return gdi32_metafile_told(recorded, lpSize);
    }

    return set_extents(hdc, true, (GuiExtents) {0, 0}, &scale, lpSize);
}

/* Every point of the program's array through one direction of the DC's mapping. */
static BOOL convert(DWORD hdc, POINT *lpPoints, LONG nCount, bool to_device)
{
    GuiCall call;
    BOOL converted = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && nCount >= 0 &&
        process_user_writable(lpPoints, (uint32_t) nCount * sizeof(POINT))) {
        converted = TRUE;
        for (LONG index = 0; index < nCount && converted; index++) {
            POINT point;

            if (!process_copy_in(&point, &lpPoints[index], sizeof(point))) {
                converted = FALSE;
                break;
            }
            point.x = to_device ? gui_axis_lp_to_dp(&dc->mapping.x, point.x)
                                : gui_axis_dp_to_lp(&dc->mapping.x, point.x);
            point.y = to_device ? gui_axis_lp_to_dp(&dc->mapping.y, point.y)
                                : gui_axis_dp_to_lp(&dc->mapping.y, point.y);
            converted = process_copy_out(&lpPoints[index], &point, sizeof(point)) ? TRUE : FALSE;
        }
    }

    gui_gateway_leave(&call);

    return converted;
}

BOOL WINAPI g32_LPtoDP(DWORD hdc, POINT *lpPoints, LONG nCount)
{
    return convert(hdc, lpPoints, nCount, true);
}

BOOL WINAPI g32_DPtoLP(DWORD hdc, POINT *lpPoints, LONG nCount)
{
    return convert(hdc, lpPoints, nCount, false);
}
