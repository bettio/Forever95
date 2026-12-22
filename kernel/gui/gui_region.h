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
 * need more rectangles than there is room for, the pieces kept so far are
 * joined where two make one rectangle, and the pieces that still do not fit
 * are dropped: the region shrinks, it never widens (documents/01 A10,
 * documents/08). What was dropped is counted, so a test can see it happen.
 *
 * An update region is a different thing and stays a bounding box, as
 * Windows 95 reports it (Q03PAINT).
 */
/*
 * 64 holds the face of a dialog round a grid of five by five controls; the
 * regions live on the kernel stacks, whose deepest use was measured before
 * this was raised from 32 (ADR-076's amendment).
 */
#define GUI_REGION_CAPACITY 64U

typedef struct GuiRegion
{
    RECT rects[GUI_REGION_CAPACITY];
    uint32_t count;
    /* Pieces dropped because they did not fit. */
    uint32_t dropped;
} GuiRegion;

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
 * @brief Keep only what lies inside a rectangle
 */
void gui_region_intersect(GuiRegion *region, RECT rect);

/**
 * @brief Take a rectangle out of the region
 */
void gui_region_subtract(GuiRegion *region, RECT rect);

/**
 * @brief Add a rectangle to the region; past the capacity, pieces are dropped as elsewhere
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
