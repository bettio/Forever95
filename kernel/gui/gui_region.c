/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_region.h"

#include <stddef.h>

#include "libk.h"

RECT gui_rect_intersect(RECT a, RECT b)
{
    RECT result = {
        a.left > b.left ? a.left : b.left,
        a.top > b.top ? a.top : b.top,
        a.right < b.right ? a.right : b.right,
        a.bottom < b.bottom ? a.bottom : b.bottom,
    };

    if (gui_rect_is_empty(result)) {
        memset(&result, 0, sizeof(result));
    }

    return result;
}

static int32_t plane_limited(int64_t position)
{
    if (position < INT32_MIN) {
        return INT32_MIN;
    }

    return position > INT32_MAX ? INT32_MAX : (int32_t) position;
}

RECT gui_rect_around(RECT rect, uint32_t by)
{
    bool leftward = rect.right < rect.left;
    bool upward = rect.bottom < rect.top;

    return (RECT) {
        plane_limited((int64_t) (leftward ? rect.right : rect.left) - by),
        plane_limited((int64_t) (upward ? rect.bottom : rect.top) - by),
        plane_limited((int64_t) (leftward ? rect.left : rect.right) + by),
        plane_limited((int64_t) (upward ? rect.top : rect.bottom) + by),
    };
}

RECT gui_rect_union(RECT a, RECT b)
{
    if (gui_rect_is_empty(a)) {
        return b;
    }
    if (gui_rect_is_empty(b)) {
        return a;
    }

    RECT result = {
        a.left < b.left ? a.left : b.left,
        a.top < b.top ? a.top : b.top,
        a.right > b.right ? a.right : b.right,
        a.bottom > b.bottom ? a.bottom : b.bottom,
    };

    return result;
}

bool gui_rect_is_empty(RECT rect)
{
    return rect.right <= rect.left || rect.bottom <= rect.top;
}

bool gui_rect_equal(RECT a, RECT b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

RECT gui_rect_offset(RECT rect, int32_t dx, int32_t dy)
{
    RECT result = {rect.left + dx, rect.top + dy, rect.right + dx, rect.bottom + dy};

    return result;
}

/*
 * Only a strip along a whole side can come off and leave a rectangle: a
 * hole, a corner or a bite from the middle of a side leaves the first as it
 * was (Q29BASE sub_hole, sub_corner).
 */
RECT gui_rect_subtract(RECT rest, RECT taken)
{
    RECT empty = {0, 0, 0, 0};

    if (gui_rect_is_empty(rest)) {
        return empty;
    }

    RECT meet = gui_rect_intersect(rest, taken);

    if (gui_rect_is_empty(meet)) {
        return rest;
    }
    if (gui_rect_equal(meet, rest)) {
        return empty;
    }
    if (meet.left == rest.left && meet.right == rest.right) {
        if (meet.top == rest.top) {
            rest.top = meet.bottom;
        } else if (meet.bottom == rest.bottom) {
            rest.bottom = meet.top;
        }
    } else if (meet.top == rest.top && meet.bottom == rest.bottom) {
        if (meet.left == rest.left) {
            rest.left = meet.right;
        } else if (meet.right == rest.right) {
            rest.right = meet.left;
        }
    }

    return rest;
}

void gui_region_init(GuiRegion *region, RECT rect)
{
    region->count = 0;
    region->dropped = 0;

    if (!gui_rect_is_empty(rect)) {
        region->rects[0] = rect;
        region->count = 1;
    }
}

void gui_region_intersect(GuiRegion *region, RECT rect)
{
    uint32_t kept = 0;

    for (uint32_t index = 0; index < region->count; index++) {
        RECT piece = gui_rect_intersect(region->rects[index], rect);

        if (!gui_rect_is_empty(piece)) {
            region->rects[kept++] = piece;
        }
    }

    region->count = kept;
}

/* Whether two pieces make one rectangle: side by side in one band, or one over the other. */
static bool joined(RECT a, RECT b, RECT *out)
{
    if (a.top == b.top && a.bottom == b.bottom && (a.right == b.left || b.right == a.left)) {
        *out = (RECT) {a.left < b.left ? a.left : b.left, a.top,
                       a.right > b.right ? a.right : b.right, a.bottom};
        return true;
    }
    if (a.left == b.left && a.right == b.right && (a.bottom == b.top || b.bottom == a.top)) {
        *out = (RECT) {a.left, a.top < b.top ? a.top : b.top, a.right,
                       a.bottom > b.bottom ? a.bottom : b.bottom};
        return true;
    }

    return false;
}

/* The same pixels in fewer pieces: every two that make one rectangle made one. */
static void coalesce(RECT *pieces, uint32_t *count)
{
    bool merged = true;

    while (merged) {
        merged = false;
        for (uint32_t first = 0; first < *count && !merged; first++) {
            for (uint32_t second = first + 1; second < *count && !merged; second++) {
                RECT both;

                if (joined(pieces[first], pieces[second], &both)) {
                    pieces[first] = both;
                    pieces[second] = pieces[--*count];
                    merged = true;
                }
            }
        }
    }
}

/*
 * A piece kept, or dropped when even the pieces kept so far, joined where
 * they can be, leave no room: a dialog's face round a dozen controls needs
 * more than its room only as the cuts leave it (Paint's Save As box, its
 * gaps unpainted until its pieces were joined).
 */
static void keep(RECT *pieces, uint32_t *count, uint32_t capacity, uint32_t *dropped, RECT piece)
{
    if (gui_rect_is_empty(piece)) {
        return;
    }
    if (*count == capacity) {
        coalesce(pieces, count);
    }
    if (*count == capacity) {
        (*dropped)++;
        return;
    }

    pieces[(*count)++] = piece;
}

/*
 * Each rectangle the cut meets becomes up to four: the bands above and below
 * it, and the parts left and right of it between them. They never overlap,
 * so neither does the region.
 */
void gui_region_subtract(GuiRegion *region, RECT rect)
{
    RECT pieces[GUI_REGION_CAPACITY];
    uint32_t count = 0;

    if (gui_rect_is_empty(rect)) {
        return;
    }

    for (uint32_t index = 0; index < region->count; index++) {
        RECT piece = region->rects[index];
        RECT cut = gui_rect_intersect(piece, rect);

        if (gui_rect_is_empty(cut)) {
            keep(pieces, &count, GUI_REGION_CAPACITY, &region->dropped, piece);
            continue;
        }

        RECT above = {piece.left, piece.top, piece.right, cut.top};
        RECT below = {piece.left, cut.bottom, piece.right, piece.bottom};
        RECT left = {piece.left, cut.top, cut.left, cut.bottom};
        RECT right = {cut.right, cut.top, piece.right, cut.bottom};

        keep(pieces, &count, GUI_REGION_CAPACITY, &region->dropped, above);
        keep(pieces, &count, GUI_REGION_CAPACITY, &region->dropped, below);
        keep(pieces, &count, GUI_REGION_CAPACITY, &region->dropped, left);
        keep(pieces, &count, GUI_REGION_CAPACITY, &region->dropped, right);
    }

    memcpy(region->rects, pieces, count * sizeof(RECT));
    region->count = count;
}

void gui_region_add(GuiRegion *region, RECT rect)
{
    if (gui_rect_is_empty(rect)) {
        return;
    }

    gui_region_subtract(region, rect);
    keep(region->rects, &region->count, GUI_REGION_CAPACITY, &region->dropped, rect);
}

bool gui_region_is_empty(const GuiRegion *region)
{
    return region->count == 0;
}

RECT gui_region_bounds(const GuiRegion *region)
{
    RECT bounds = {0, 0, 0, 0};

    for (uint32_t index = 0; index < region->count; index++) {
        bounds = gui_rect_union(bounds, region->rects[index]);
    }

    return bounds;
}

bool gui_region_contains(const GuiRegion *region, int32_t x, int32_t y)
{
    for (uint32_t index = 0; index < region->count; index++) {
        RECT rect = region->rects[index];

        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
            return true;
        }
    }

    return false;
}
