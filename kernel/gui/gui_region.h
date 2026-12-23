/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_REGION_H_
#define _GUI_REGION_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A visible region: the part of a window no window above it covers, as a
 * list of rectangles that never overlap. It is what drawing is clipped to,
 * so it must never claim a pixel it does not own. When a subtraction would
 * need more rectangles than the region holds itself, the pieces kept so far
 * are joined where two make one rectangle, and then it asks for more room
 * (ADR-674). Only where there is none to be had are pieces dropped: the
 * region shrinks, it never widens (documents/01 A10, documents/08). What was
 * dropped is counted, so a test can see it happen.
 *
 * An update region is a different thing and stays a bounding box, as
 * Windows 95 reports it (Q03PAINT).
 */
/*
 * 64 holds the face of a dialog round a grid of five by five controls; the
 * regions live on the kernel stacks, whose deepest use was measured before
 * this was raised from 32 (ADR-076's amendment).
 */
#define GUI_REGION_OWN 64U

/* Never assigned whole, which would leave two of them with one's pieces: gui_region_inside. */
typedef struct GuiRegion
{
    /* Its pieces, in itself or in one half of the room it was given. */
    RECT *rects;
    uint32_t count;
    /* How many pieces there is room for where they are. */
    uint32_t room;
    /* Room for twice as many, half for the pieces and half to make the next ones in; or NULL. */
    RECT *given;
    /* Pieces dropped because there was no room for them. */
    uint32_t dropped;
    RECT own[GUI_REGION_OWN];
} GuiRegion;

/**
 * @brief Where a region that outgrows itself gets room
 *
 * What it had before must stay good until the same region asks again: its
 * pieces are still to be copied. Nothing says when the region is done with
 * the room, since a region is a local that is only left behind: whoever
 * gives room has to know by itself.
 *
 * @param region The region that asks
 * @param rects How many rectangles the room must hold
 * @return The room, or NULL when there is none to be had
 */
typedef RECT *(*gui_region_room_t)(const GuiRegion *region, uint32_t rects);

/**
 * @brief Say where regions get room; NULL, as at first, for nowhere
 */
void gui_region_set_room(gui_region_room_t room);

/**
 * @brief The intersection of two rectangles, empty if they do not meet
 */
RECT gui_rect_intersect(RECT a, RECT b);

/**
 * @brief The smallest rectangle holding both; an empty one adds nothing
 */
RECT gui_rect_union(RECT a, RECT b);

/**
 * @brief A rectangle with its sides in order, each moved out by @p by
 *
 * Every pixel a figure can reach whose corners a program gave: either way
 * round, and as far out as numbers go, where a side stops.
 */
RECT gui_rect_around(RECT rect, uint32_t by);

/**
 * @brief Whether a rectangle holds no pixel
 */
bool gui_rect_is_empty(RECT rect);

/**
 * @brief A rectangle moved by dx, dy
 */
RECT gui_rect_offset(RECT rect, int32_t dx, int32_t dy);

/**
 * @brief Whether two rectangles are the same four numbers
 */
bool gui_rect_equal(RECT a, RECT b);

/**
 * @brief What is left of a rectangle once another is taken away, as one rectangle
 *
 * @return Empty when nothing is left; the first unchanged when what is left
 *         is not a rectangle
 */
RECT gui_rect_subtract(RECT rest, RECT taken);

/**
 * @brief A region of one rectangle, or an empty one
 */
void gui_region_init(GuiRegion *region, RECT rect);

/**
 * @brief What of another region lies inside a rectangle, in pieces of its own
 */
void gui_region_inside(GuiRegion *region, const GuiRegion *source, RECT rect);

/**
 * @brief The same, a number of pieces at a time
 *
 * As many of the region's pieces as @p part holds itself are cut at a time,
 * so @p part never needs more room, however large the region is.
 *
 * @param from Which piece to start from: 0, and then what the last call answered
 * @return Which piece to go on from, @p region's count once all are done
 */
uint32_t gui_region_cut(GuiRegion *part, const GuiRegion *region, uint32_t from, RECT rect);

/**
 * @brief Keep only what lies inside a rectangle
 */
void gui_region_intersect(GuiRegion *region, RECT rect);

/**
 * @brief Take a rectangle out of the region
 */
void gui_region_subtract(GuiRegion *region, RECT rect);

/**
 * @brief Keep only what lies inside a shape
 *
 * @param rects The shape's rectangles as a GuiRgn has them (gui_rgn.h)
 * @param dx, dy How far the shape is moved first
 */
void gui_region_intersect_shape(GuiRegion *region, const RECT *rects, uint32_t count, int32_t dx,
                                int32_t dy);

/**
 * @brief Take out what lies inside a shape
 *
 * The work goes by the region's pieces times the shape's rows, and what is
 * left is cut into no more pieces than those rows need.
 *
 * @param within The part of the screen where the shape counts, best its own
 *        box or less
 */
void gui_region_subtract_shape(GuiRegion *region, const RECT *rects, uint32_t count, int32_t dx,
                               int32_t dy, RECT within);

/**
 * @brief Add a rectangle to the region
 */
void gui_region_add(GuiRegion *region, RECT rect);

/**
 * @brief Whether the region holds no pixel
 */
bool gui_region_is_empty(const GuiRegion *region);

/**
 * @brief The smallest rectangle holding the whole region
 */
RECT gui_region_bounds(const GuiRegion *region);

/**
 * @brief Whether a pixel is in the region
 */
bool gui_region_contains(const GuiRegion *region, int32_t x, int32_t y);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_REGION_H_ */
