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

static gui_region_room_t more_room;

void gui_region_set_room(gui_region_room_t room)
{
    more_room = room;
}

void gui_region_init(GuiRegion *region, RECT rect)
{
    region->rects = region->own;
    region->count = 0;
    region->room = GUI_REGION_OWN;
    region->given = NULL;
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

/* A region's next pieces, made beside the ones they are made from. */
typedef struct Making
{
    GuiRegion *region;
    RECT *pieces;
    uint32_t count;
    RECT own[GUI_REGION_OWN];
} Making;

static void making_begin(Making *making, GuiRegion *region)
{
    making->region = region;
    making->count = 0;
    making->pieces = making->own;
    if (region->given != NULL) {
        making->pieces =
            region->rects == region->given ? region->given + region->room : region->given;
    }
}

static void making_end(Making *making)
{
    GuiRegion *region = making->region;

    if (region->given != NULL) {
        region->rects = making->pieces;
    } else {
        memcpy(region->rects, making->pieces, making->count * sizeof(RECT));
    }
    region->count = making->count;
}

/* Twice the room, the region's pieces and the ones being made both moved there. */
static bool grow(Making *making)
{
    GuiRegion *region = making->region;
    uint32_t room = region->room * 2U;
    RECT *given = more_room != NULL ? more_room(region, room * 2U) : NULL;

    if (given == NULL) {
        return false;
    }

    memcpy(given, region->rects, region->count * sizeof(RECT));
    memcpy(given + room, making->pieces, making->count * sizeof(RECT));
    region->rects = given;
    region->given = given;
    region->room = room;
    making->pieces = given + room;

    return true;
}

/*
 * A piece kept. Before a region asks for room its pieces are joined where
 * they can be: a dialog's face round a dozen controls needs more than the
 * region holds itself only as the cuts leave it (Paint's Save As box).
 */
static void keep(Making *making, RECT piece)
{
    GuiRegion *region = making->region;

    if (gui_rect_is_empty(piece)) {
        return;
    }
    if (making->count == region->room && region->given == NULL) {
        coalesce(making->pieces, &making->count);
    }
    if (making->count == region->room && !grow(making)) {
        region->dropped++;
        return;
    }

    making->pieces[making->count++] = piece;
}

/*
 * Each rectangle the cut meets becomes up to four: the bands above and below
 * it, and the parts left and right of it between them. They never overlap,
 * so neither does the region.
 */
static void keep_around(Making *making, RECT piece, RECT rect)
{
    RECT cut = gui_rect_intersect(piece, rect);

    if (gui_rect_is_empty(cut)) {
        keep(making, piece);
        return;
    }

    RECT above = {piece.left, piece.top, piece.right, cut.top};
    RECT below = {piece.left, cut.bottom, piece.right, piece.bottom};
    RECT left = {piece.left, cut.top, cut.left, cut.bottom};
    RECT right = {cut.right, cut.top, piece.right, cut.bottom};

    keep(making, above);
    keep(making, below);
    keep(making, left);
    keep(making, right);
}

void gui_region_subtract(GuiRegion *region, RECT rect)
{
    Making making;

    if (gui_rect_is_empty(rect)) {
        return;
    }

    making_begin(&making, region);
    for (uint32_t index = 0; index < region->count; index++) {
        keep_around(&making, region->rects[index], rect);
    }
    making_end(&making);
}

static void keep_inside(Making *making, RECT rect)
{
    const GuiRegion *region = making->region;

    for (uint32_t index = 0; !gui_rect_is_empty(rect) && index < region->count; index++) {
        keep(making, gui_rect_intersect(region->rects[index], rect));
    }
}

void gui_region_intersect_shape(GuiRegion *region, const RECT *rects, uint32_t count, int32_t dx,
                                int32_t dy)
{
    Making making;

    making_begin(&making, region);
    for (uint32_t index = 0; index < count; index++) {
        keep_inside(&making, gui_rect_offset(rects[index], dx, dy));
    }
    making_end(&making);
}

/* What lies around @p within first, then in it what is over, beside and under each row's spans. */
void gui_region_subtract_shape(GuiRegion *region, const RECT *rects, uint32_t count, int32_t dx,
                               int32_t dy, RECT within)
{
    Making making;
    RECT rest = within;

    if (gui_rect_is_empty(within)) {
        return;
    }

    making_begin(&making, region);
    for (uint32_t index = 0; index < region->count; index++) {
        keep_around(&making, region->rects[index], within);
    }
    for (uint32_t index = 0; index < count;) {
        RECT row = gui_rect_offset(rects[index], dx, dy);
        RECT over = {within.left, rest.top, within.right, row.top};
        RECT gap = {within.left, row.top, row.left, row.bottom};

        keep_inside(&making, gui_rect_intersect(over, within));
        for (; index < count && rects[index].top + dy == row.top; index++) {
            gap.right = rects[index].left + dx;
            keep_inside(&making, gui_rect_intersect(gap, within));
            gap.left = rects[index].right + dx;
        }
        gap.right = within.right;
        keep_inside(&making, gui_rect_intersect(gap, within));
        rest.top = row.bottom > rest.top ? row.bottom : rest.top;
    }
    keep_inside(&making, rest);
    making_end(&making);
}

void gui_region_add(GuiRegion *region, RECT rect)
{
    Making making;

    if (gui_rect_is_empty(rect)) {
        return;
    }

    making_begin(&making, region);
    for (uint32_t index = 0; index < region->count; index++) {
        keep_around(&making, region->rects[index], rect);
    }
    keep(&making, rect);
    making_end(&making);
}

void gui_region_inside(GuiRegion *region, const GuiRegion *source, RECT rect)
{
    Making making;

    gui_region_init(region, (RECT) {0, 0, 0, 0});
    making_begin(&making, region);
    for (uint32_t index = 0; index < source->count; index++) {
        keep(&making, gui_rect_intersect(source->rects[index], rect));
    }
    making_end(&making);
    region->dropped += source->dropped;
}

uint32_t gui_region_cut(GuiRegion *part, const GuiRegion *region, uint32_t from, RECT rect)
{
    uint32_t left = region->count - from;
    uint32_t taken = left < GUI_REGION_OWN ? left : GUI_REGION_OWN;

    gui_region_init(part, (RECT) {0, 0, 0, 0});
    memcpy(part->rects, region->rects + from, taken * sizeof(RECT));
    part->count = taken;
    gui_region_intersect(part, rect);

    return from + taken;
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
