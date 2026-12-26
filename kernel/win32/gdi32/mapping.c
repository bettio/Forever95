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
 * How a DC maps the points a program gives: its mode, the origins and the
 * extents of its window and its viewport. Every drawing call maps its points
 * through them (gui_dc.h).
 */

#define MM_ANISOTROPIC 8

static BOOL put_point(POINT *out, int32_t x, int32_t y)
{
    POINT point = {x, y};

    return out == NULL || process_copy_out(out, &point, sizeof(point)) ? TRUE : FALSE;
}

/*
 * Every DC draws in MM_TEXT, its two origins aside. Another mode can be
 * named, which answers the one in force, but nothing is drawn by it, and the
 * extents of MM_TEXT are one by one whatever is asked (PROVISIONAL).
 */
LONG WINAPI g32_SetMapMode(DWORD hdc, LONG fnMapMode)
{
    GuiCall call;
    const uint32_t mode[] = {(uint32_t) fnMapMode};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETMAPMODE, mode, 1, &recorded)) {
        return recorded;
    }

    gui_gateway_enter(&call, GuiOpQuery);

    LONG previous =
        gdi32_own_dc(&call, hdc) != NULL && fnMapMode >= MM_TEXT && fnMapMode <= MM_ANISOTROPIC
            ? MM_TEXT
            : 0;

    gui_gateway_leave(&call);

    return previous;
}

LONG WINAPI g32_GetMapMode(DWORD hdc)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpQuery);

    LONG mode = gdi32_own_dc(&call, hdc) != NULL ? MM_TEXT : 0;

    gui_gateway_leave(&call);

    return mode;
}

static BOOL set_extent(DWORD hdc, SIZE *lpSize)
{
    GuiCall call;
    SIZE extent = {1, 1};
    BOOL answered = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        answered =
            lpSize == NULL || process_copy_out(lpSize, &extent, sizeof(extent)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return answered;
}

BOOL WINAPI g32_SetWindowExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETWINDOWEXT, extent, 2, &recorded)) {
        return recorded;
    }

    return set_extent(hdc, lpSize);
}

BOOL WINAPI g32_SetViewportExtEx(DWORD hdc, LONG nXExtent, LONG nYExtent, SIZE *lpSize)
{
    const uint32_t extent[] = {(uint32_t) nYExtent, (uint32_t) nXExtent};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETVIEWPORTEXT, extent, 2, &recorded)) {
        return recorded;
    }

    return set_extent(hdc, lpSize);
}

/* The origin before goes to @p lpPoint when there is one. */
static BOOL set_origin(DWORD hdc, bool window, bool relative, LONG x, LONG y, POINT *lpPoint)
{
    GuiCall call;
    BOOL done = FALSE;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        int32_t *origin_x = window ? &dc->window_x : &dc->viewport_x;
        int32_t *origin_y = window ? &dc->window_y : &dc->viewport_y;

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
        return recorded;
    }

    return set_origin(hdc, true, false, X, Y, lpPoint);
}

BOOL WINAPI g32_OffsetWindowOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint)
{
    return set_origin(hdc, true, true, nXOffset, nYOffset, lpPoint);
}

BOOL WINAPI g32_SetViewportOrgEx(DWORD hdc, LONG X, LONG Y, POINT *lpPoint)
{
    const uint32_t origin[] = {(uint32_t) Y, (uint32_t) X};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SETVIEWPORTORG, origin, 2, &recorded)) {
        return recorded;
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
        done = put_point(lpPoint, dc->window_x, dc->window_y);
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
        done = put_point(lpPoint, dc->viewport_x, dc->viewport_y);
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_OffsetViewportOrgEx(DWORD hdc, LONG nXOffset, LONG nYOffset, POINT *lpPoint)
{
    return set_origin(hdc, false, true, nXOffset, nYOffset, lpPoint);
}

/*
 * Every DC draws in MM_TEXT: its extents are one by one, and scaling them
 * changes nothing; each answers them, TRUE (PROVISIONAL).
 */
static BOOL one_by_one(DWORD hdc, SIZE *lpSize)
{
    GuiCall call;
    BOOL done = FALSE;
    SIZE extent = {1, 1};

    gui_gateway_enter(&call, GuiOpQuery);

    if (gdi32_own_dc(&call, hdc) != NULL) {
        done = lpSize == NULL || process_copy_out(lpSize, &extent, sizeof(extent)) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return done;
}

BOOL WINAPI g32_GetViewportExtEx(DWORD hdc, SIZE *lpSize)
{
    return lpSize != NULL ? one_by_one(hdc, lpSize) : FALSE;
}

BOOL WINAPI g32_GetWindowExtEx(DWORD hdc, SIZE *lpSize)
{
    return lpSize != NULL ? one_by_one(hdc, lpSize) : FALSE;
}

BOOL WINAPI g32_ScaleViewportExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                   SIZE *lpSize)
{
    (void) Xnum;
    (void) Xdenom;
    (void) Ynum;
    (void) Ydenom;

    return one_by_one(hdc, lpSize);
}

BOOL WINAPI g32_ScaleWindowExtEx(DWORD hdc, LONG Xnum, LONG Xdenom, LONG Ynum, LONG Ydenom,
                                 SIZE *lpSize)
{
    const uint32_t scale[] = {(uint32_t) Ydenom, (uint32_t) Ynum, (uint32_t) Xdenom,
                              (uint32_t) Xnum};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_SCALEWINDOWEXT, scale, 4, &recorded)) {
        return recorded;
    }
    (void) Xnum;
    (void) Xdenom;
    (void) Ynum;
    (void) Ydenom;

    return one_by_one(hdc, lpSize);
}

/* Every point of the program's array through one direction of MM_TEXT's mapping. */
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
            point.x = to_device ? gui_dc_device_x(dc, point.x) : gui_dc_logical_x(dc, point.x);
            point.y = to_device ? gui_dc_device_y(dc, point.y) : gui_dc_logical_y(dc, point.y);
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
