/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_EDGE_H_
#define _GUI_EDGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "draw.h"
#include "gui_dc.h"
#include "surface.h"
#include "user32_abi.h"

/**
 * @file
 * @brief DrawEdge's and DrawFrameControl's drawing, as Windows 95 draws it
 *
 * Pure: it draws into a surface, clipped, in the system colours, and reads
 * nothing else. The rules are Q19DRAW's (specs/win95-calc-measured.md).
 */

/* DrawEdge's borders and flags, as a program passes them. */
#define GUI_BDR_RAISEDOUTER 0x0001U
#define GUI_BDR_SUNKENOUTER 0x0002U
#define GUI_BDR_RAISEDINNER 0x0004U
#define GUI_BDR_SUNKENINNER 0x0008U
#define GUI_EDGE_RAISED (GUI_BDR_RAISEDOUTER | GUI_BDR_RAISEDINNER)
#define GUI_EDGE_SUNKEN (GUI_BDR_SUNKENOUTER | GUI_BDR_SUNKENINNER)
#define GUI_BF_LEFT 0x0001U
#define GUI_BF_TOP 0x0002U
#define GUI_BF_RIGHT 0x0004U
#define GUI_BF_BOTTOM 0x0008U
#define GUI_BF_RECT 0x000FU
#define GUI_BF_DIAGONAL 0x0010U
#define GUI_BF_MIDDLE 0x0800U
#define GUI_BF_SOFT 0x1000U
#define GUI_BF_ADJUST 0x2000U
#define GUI_BF_FLAT 0x4000U
#define GUI_BF_MONO 0x8000U

/* DrawFrameControl's types and states. */
#define GUI_DFC_SCROLL 3U
#define GUI_DFC_BUTTON 4U
#define GUI_DFCS_SCROLLUP 0x0000U
#define GUI_DFCS_SCROLLDOWN 0x0001U
#define GUI_DFCS_SCROLLLEFT 0x0002U
#define GUI_DFCS_SCROLLRIGHT 0x0003U
#define GUI_DFCS_SCROLLCOMBOBOX 0x0005U
#define GUI_DFCS_SCROLLSIZEGRIP 0x0008U
#define GUI_DFCS_BUTTONCHECK 0x0000U
#define GUI_DFCS_BUTTONRADIO 0x0004U
#define GUI_DFCS_BUTTONPUSH 0x0010U
#define GUI_DFCS_TYPEMASK 0x00FFU
#define GUI_DFCS_INACTIVE 0x0100U
#define GUI_DFCS_PUSHED 0x0200U
#define GUI_DFCS_CHECKED 0x0400U
#define GUI_DFCS_ADJUSTRECT 0x2000U
#define GUI_DFCS_FLAT 0x4000U

/*
 * Where a figure is drawn. With no DC its rectangle is in the surface's
 * coordinates. With one it is in the DC's logical coordinates, and each piece
 * goes through the DC's mapping by itself: where a unit is a pixel and a half
 * the lines of an edge are one pixel wide or two, and where it is less than
 * a pixel most are not drawn at all (Q119MDR fills).
 */
typedef struct GuiEdgePlace
{
    GfxSurface *surface;
    const GfxRect *clip;
    const GuiDc *dc;
} GuiEdgePlace;

/**
 * @brief Draw DrawEdge's rings, and fill what they enclose for BF_MIDDLE
 *
 * Each ring is drawn with its top and left sides first and its bottom and
 * right sides over them, each side as long as the rectangle, on the sides
 * the flags name; the inner ring is the rectangle moved in by one on those
 * sides. BF_SOFT changes the top and left colours only.
 *
 * @param surface Where to draw, or NULL to work out only the answer and
 *                the rectangle
 * @param rect In the surface's coordinates; with BF_ADJUST it is moved in
 *             past the rings on the sides named
 * @return Always true: every combination draws something or nothing, as
 *         Windows 95 answered 1 for each (PROVISIONAL for BF_DIAGONAL, whose
 *         answer was not measured)
 */
bool gui_edge_draw(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t edge,
                   uint32_t flags);

/**
 * @brief gui_edge_draw in a place that may be a DC's
 */
bool gui_edge_draw_at(const GuiEdgePlace *place, RECT *rect, uint32_t edge, uint32_t flags);

/**
 * @brief Draw a DFC_BUTTON or DFC_SCROLL frame control
 *
 * A push button is a soft raised edge over the face, pushed or checked a
 * soft sunken one, flat a shadow ring; a check box and a radio button are
 * Windows 95's 12-pixel glyphs, centred (Q19DRAW). A scroll arrow is a
 * raised edge, sunken when pushed, with a black triangle that a push moves
 * down and right by one; inactive, the triangle is grey over a white copy
 * of itself one pixel down and right. The size grip is its diagonal lines
 * in the bottom right corner (Q23SCROL). DFC_CAPTION and DFC_MENU are not
 * drawn (PROVISIONAL).
 *
 * @param surface Where to draw, or NULL to work out only the answer and
 *                the rectangle
 * @param rect In the surface's coordinates; moved in by 2 for DFCS_ADJUSTRECT
 * @return Whether the type is one this draws (DFC_BUTTON, DFC_SCROLL)
 */
bool gui_edge_frame_control(GfxSurface *surface, const GfxRect *clip, RECT *rect, uint32_t type,
                            uint32_t state);

/**
 * @brief gui_edge_frame_control in a place that may be a DC's
 */
bool gui_edge_frame_control_at(const GuiEdgePlace *place, RECT *rect, uint32_t type,
                               uint32_t state);

/**
 * @brief Every pixel gui_edge_draw or gui_edge_frame_control can draw for @p rect
 *
 * More than the rectangle: a check box and a radio button keep their 12
 * pixels in a smaller one, about its middle, and a diagonal edge of one given
 * backwards runs out of it by its longer side.
 */
RECT gui_edge_reach(RECT rect);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_EDGE_H_ */
