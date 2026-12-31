/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gdi32.h"

#include "gdi32_internal.h"
#include "gui_dc.h"
#include "gui_gateway.h"
#include "gui_gdi.h"
#include "gui_rgn.h"
#include "process.h"
#include "user32_internal.h"

/*
 * A DC's clip region, the program's (Q36RGN clip). It is kept in device
 * coordinates, so the logical rectangles the calls take go through the DC's
 * origins first, and moving an origin afterwards moves nothing that was
 * cut (Q36RGN savedc: 5,6,23,24 read back through a window origin of 3,4).
 * The calls answer the type of what the DC can then draw into: its visible
 * region, which another window over it makes complex, cut by its clips.
 */

/* RectVisible's answer for a rectangle that can be seen (Q36RGN visible redge, wvisible clear). */
#define RECT_VISIBLE_TRUE 259U

/* GetClipRgn's answer when anything fails. */
#define CLIP_ERROR (-1)

/* The rectangles a region object names, or 0. */
static uint32_t region_of(DWORD hrgn)
{
    GuiGdiObject object;

    if (!gui_gdi_find(&user32_desktop()->gdi, hrgn, &object) || object.kind != GuiGdiRegion) {
        return 0;
    }

    return object.region;
}

/* A logical rectangle in the DC's device coordinates, its corners in order. */
static RECT device_rect(const GuiDc *dc, LONG left, LONG top, LONG right, LONG bottom)
{
    RECT rect = {gui_dc_device_x(dc, left), gui_dc_device_y(dc, top), gui_dc_device_x(dc, right),
                 gui_dc_device_y(dc, bottom)};

    return gui_rect_around(rect, 0);
}

/*
 * The type of what the DC can draw into, and its box in logical
 * coordinates when asked for; GUI_RGN_ERROR when it cannot be worked out.
 */
static uint32_t drawable_type(const GuiDc *dc, RECT *box_out)
{
    uint32_t region = user32_dc_drawable(dc);
    const GuiRgn *rgn = user32_region(region);

    if (rgn == NULL) {
        return GUI_RGN_ERROR;
    }

    uint32_t type = gui_rgn_type(rgn);

    if (box_out != NULL) {
        RECT box = rgn->box;

        box_out->left = gui_dc_logical_x(dc, box.left);
        box_out->top = gui_dc_logical_y(dc, box.top);
        box_out->right = gui_dc_logical_x(dc, box.right);
        box_out->bottom = gui_dc_logical_y(dc, box.bottom);
        if (type == GUI_RGN_NULL) {
            *box_out = (RECT) {0, 0, 0, 0};
        }
    }
    user32_region_free(region);

    return type;
}

/*
 * The DC's clip region, made when it has none from the whole of what the
 * DC covers, in device coordinates (PROVISIONAL: what Windows 95 starts
 * from is unmeasured; drawing never reaches past it anyway).
 */
static uint32_t own_clip(GuiDc *dc)
{
    if (dc->clip_region != 0) {
        return dc->clip_region;
    }

    uint32_t region = user32_region_new();
    RECT whole = gui_rect_offset(dc->clip, -dc->origin_x, -dc->origin_y);

    if (region != 0 && !user32_region_set_rect(region, whole)) {
        user32_region_free(region);
        region = 0;
    }
    dc->clip_region = region;

    return region;
}

/* A DC whose clip is now @p region, or none; the type of what it can draw into. */
static uint32_t select_clip(GuiDc *dc, uint32_t region)
{
    if (region == 0) {
        user32_region_free(dc->clip_region);
        dc->clip_region = 0;
        return drawable_type(dc, NULL);
    }

    uint32_t clip = dc->clip_region != 0 ? dc->clip_region : user32_region_new();

    if (clip == 0 || !user32_region_copy_rgn(clip, user32_region(region))) {
        if (clip != dc->clip_region) {
            user32_region_free(clip);
        }
        return GUI_RGN_ERROR;
    }
    dc->clip_region = clip;

    return drawable_type(dc, NULL);
}

uint32_t gdi32_select_clip(GuiDc *dc, DWORD hrgn)
{
    uint32_t region = region_of(hrgn);

    if (hrgn != 0 && region == 0) {
        return GUI_RGN_ERROR;
    }

    return select_clip(dc, region);
}

LONG WINAPI g32_SelectClipRgn(DWORD hdc, DWORD hrgn)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        answer = (LONG) gdi32_select_clip(dc, hrgn);
    }

    gui_gateway_leave(&call);

    return answer;
}

/*
 * RGN_COPY is SelectClipRgn's; any other mode combines the clip, the whole
 * DC when it has none, with the region, which then has to exist
 * (PROVISIONAL: Q100GDI).
 */
LONG WINAPI g32_ExtSelectClipRgn(DWORD hdc, DWORD hrgn, LONG fnMode)
{
    if (fnMode == (LONG) GUI_RGN_COPY) {
        return g32_SelectClipRgn(hdc, hrgn);
    }

    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t region = region_of(hrgn);

    if (dc != NULL && region != 0 && fnMode >= (LONG) GUI_RGN_AND &&
        fnMode <= (LONG) GUI_RGN_DIFF) {
        uint32_t clip = own_clip(dc);

        if (clip != 0 && user32_region_combine(clip, clip, region, (uint32_t) fnMode)) {
            answer = (LONG) drawable_type(dc, NULL);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/* 1 with the clip copied into @p hrgn; 0 for a DC with none, every window system DC included. */
LONG WINAPI g32_GetClipRgn(DWORD hdc, DWORD hrgn)
{
    GuiCall call;
    LONG answer = CLIP_ERROR;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t region = region_of(hrgn);

    if (dc != NULL && region != 0) {
        if (dc->clip_region == 0) {
            answer = 0;
        } else if (user32_region_copy_rgn(region, user32_region(dc->clip_region))) {
            answer = 1;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

LONG WINAPI g32_GetClipBox(DWORD hdc, RECT *lprc)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    RECT box;

    if (dc != NULL) {
        uint32_t type = drawable_type(dc, &box);

        if (type != GUI_RGN_ERROR && process_copy_out(lprc, &box, sizeof(box))) {
            answer = (LONG) type;
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

/* IntersectClipRect and ExcludeClipRect: the clip cut by a logical rectangle. */
static LONG cut_clip(DWORD hdc, LONG left, LONG top, LONG right, LONG bottom, uint32_t mode)
{
    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;
    const uint32_t box[] = {(uint32_t) bottom, (uint32_t) right, (uint32_t) top, (uint32_t) left};
    BOOL recorded;

    if (gdi32_metafile_record(hdc,
                              mode == GUI_RGN_AND ? META_INTERSECTCLIPRECT : META_EXCLUDECLIPRECT,
                              box, 4, &recorded)) {
        return (LONG) recorded;
    }

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        uint32_t clip = own_clip(dc);

        if (clip != 0 &&
            user32_region_combine_rect(clip, device_rect(dc, left, top, right, bottom), mode)) {
            answer = (LONG) drawable_type(dc, NULL);
        }
    }

    gui_gateway_leave(&call);

    return answer;
}

LONG WINAPI g32_IntersectClipRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                  LONG nBottomRect)
{
    return cut_clip(hdc, nLeftRect, nTopRect, nRightRect, nBottomRect, GUI_RGN_AND);
}

LONG WINAPI g32_ExcludeClipRect(DWORD hdc, LONG nLeftRect, LONG nTopRect, LONG nRightRect,
                                LONG nBottomRect)
{
    return cut_clip(hdc, nLeftRect, nTopRect, nRightRect, nBottomRect, GUI_RGN_DIFF);
}

/*
 * With no clip region there is nothing to move, and the answer is the type
 * all the same. The offset is a logical distance (Q119MTX moved).
 */
LONG WINAPI g32_OffsetClipRgn(DWORD hdc, LONG nXOffset, LONG nYOffset)
{
    const uint32_t offset[] = {(uint32_t) nYOffset, (uint32_t) nXOffset};
    BOOL recorded;

    if (gdi32_metafile_record(hdc, META_OFFSETCLIPRGN, offset, 2, &recorded)) {
        return recorded;
    }

    GuiCall call;
    LONG answer = (LONG) GUI_RGN_ERROR;

    gui_gateway_enter(&call, GuiOpGdiObject);

    GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL) {
        user32_region_offset(dc->clip_region, gui_axis_device_distance(&dc->mapping.x, nXOffset),
                             gui_axis_device_distance(&dc->mapping.y, nYOffset));
        answer = (LONG) drawable_type(dc, NULL);
    }

    gui_gateway_leave(&call);

    return answer;
}

/* PROVISIONAL: Q36RGN measured only points that cannot be seen; one that can answers 1. */
BOOL WINAPI g32_PtVisible(DWORD hdc, LONG X, LONG Y)
{
    GuiCall call;
    BOOL seen = FALSE;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);
    uint32_t region = dc != NULL ? user32_dc_drawable(dc) : 0U;
    const GuiRgn *rgn = user32_region(region);

    if (rgn != NULL && gui_rgn_contains(rgn, gui_dc_device_x(dc, X), gui_dc_device_y(dc, Y))) {
        seen = TRUE;
    }
    user32_region_free(region);

    gui_gateway_leave(&call);

    return seen;
}

BOOL WINAPI g32_RectVisible(DWORD hdc, const RECT *lprc)
{
    GuiCall call;
    BOOL seen = FALSE;
    RECT rect;

    gui_gateway_enter(&call, GuiOpQuery);

    const GuiDc *dc = gdi32_own_dc(&call, hdc);

    if (dc != NULL && process_copy_in(&rect, lprc, sizeof(rect))) {
        uint32_t region = user32_dc_drawable(dc);
        const GuiRgn *rgn = user32_region(region);

        if (rgn != NULL &&
            gui_rgn_overlaps(rgn, device_rect(dc, rect.left, rect.top, rect.right, rect.bottom))) {
            seen = (BOOL) RECT_VISIBLE_TRUE;
        }
        user32_region_free(region);
    }

    gui_gateway_leave(&call);

    return seen;
}
