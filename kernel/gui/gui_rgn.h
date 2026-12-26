/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_RGN_H_
#define _GUI_RGN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * A region as GDI keeps one, which GetRegionData shows (Q36RGN): rectangles
 * in bands from the top, each band's from the left with a gap between any
 * two, and no two bands that touch with the same spans. A region has only
 * one such form, so two regions are equal exactly when their rectangles are.
 *
 * Unlike a visible region (gui_region.h) it is exact, whatever it costs in
 * rectangles. They live in the caller's storage: an operation whose result
 * does not fit answers false and leaves the destination empty, and the
 * caller grows the storage and asks again.
 */
typedef struct GuiRgn
{
    RECT *rects;
    uint32_t capacity;
    uint32_t count;
    /*
     * A rectangle holding the region, which GetRgnBox answers: the smallest,
     * but of a polygon's region the points' own; 0, 0, 0, 0 when it is empty.
     */
    RECT box;
} GuiRgn;

/* What GetRgnBox and CombineRgn answer: NULLREGION, SIMPLEREGION, COMPLEXREGION. */
#define GUI_RGN_ERROR 0U
#define GUI_RGN_NULL 1U
#define GUI_RGN_SIMPLE 2U
#define GUI_RGN_COMPLEX 3U

/* CombineRgn's modes, RGN_AND to RGN_COPY. */
#define GUI_RGN_AND 1U
#define GUI_RGN_OR 2U
#define GUI_RGN_XOR 3U
#define GUI_RGN_DIFF 4U
#define GUI_RGN_COPY 5U

/**
 * @brief An empty region over @p capacity rectangles of @p storage
 */
void gui_rgn_init(GuiRgn *rgn, RECT *storage, uint32_t capacity);

/**
 * @brief Make the region one rectangle, its corners in either order
 *
 * A rectangle with no width or no height makes an empty region (Q36RGN
 * empty, thin).
 *
 * @return False only when there is no room for the one rectangle
 */
bool gui_rgn_set_rect(GuiRgn *rgn, RECT rect);

/**
 * @brief How many rectangles gui_rgn_set_ellipse needs for @p box at most
 */
uint32_t gui_rgn_ellipse_rows(RECT box);

/**
 * @brief Make the region CreateEllipticRgn's ellipse in @p box
 *
 * @return False when the rows do not fit, the region then empty
 */
bool gui_rgn_set_ellipse(GuiRgn *rgn, RECT box);

/**
 * @brief Make the region CreateRoundRectRgn's: @p box with the four quarters
 *        of an ellipse of @p corner_width by @p corner_height at its corners
 *
 * The ellipse is no larger than the box, and needs gui_rgn_ellipse_rows.
 * Corners under 2 pixels leave the box square.
 *
 * @return False when the rows do not fit, or a side is longer than
 *         GFX_CORNER_MAX_EXTENT, the region then empty
 */
bool gui_rgn_set_round_rect(GuiRgn *rgn, RECT box, int32_t corner_width, int32_t corner_height);

/**
 * @brief Combine two regions into a third, as CombineRgn does
 *
 * @param out Must be neither @p a nor @p b
 * @param b Not read for GUI_RGN_COPY
 * @return False when the result does not fit, @p out then empty
 */
bool gui_rgn_combine(GuiRgn *out, const GuiRgn *a, const GuiRgn *b, uint32_t mode);

/**
 * @brief Copy a region into another's storage
 *
 * @return False when it does not fit, @p out then empty
 */
bool gui_rgn_copy(GuiRgn *out, const GuiRgn *source);

/**
 * @brief The union of pieces that never overlap, such as a visible region's
 *
 * @return False when it does not fit, @p out then empty
 */
bool gui_rgn_from_pieces(GuiRgn *out, const RECT *pieces, uint32_t count);

/**
 * @brief Move the region by dx, dy
 */
void gui_rgn_offset(GuiRgn *rgn, int32_t dx, int32_t dy);

/**
 * @brief GUI_RGN_NULL, GUI_RGN_SIMPLE or GUI_RGN_COMPLEX, by the rectangle count
 */
uint32_t gui_rgn_type(const GuiRgn *rgn);

/**
 * @brief Whether two regions hold the same pixels
 */
bool gui_rgn_equal(const GuiRgn *a, const GuiRgn *b);

/**
 * @brief Whether a pixel is in the region
 *
 * A rectangle holds its left and top edges but not its right and bottom
 * ones (Q36RGN tests).
 */
bool gui_rgn_contains(const GuiRgn *rgn, int32_t x, int32_t y);

/**
 * @brief Whether any pixel of @p rect is in the region
 */
bool gui_rgn_overlaps(const GuiRgn *rgn, RECT rect);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_RGN_H_ */
