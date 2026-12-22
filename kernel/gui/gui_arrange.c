/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_arrange.h"

#include <stddef.h>

#include "gui_window.h"

#define GUI_CASCADE_ROOM 66

static uint32_t gui_arrange_count_places(const GuiArrangeSlot *slots, uint32_t count)
{
    uint32_t places = 0U;

    for (uint32_t i = 0U; i < count; i++) {
        if (slots[i].kind != GuiArrangeLeft) {
            places++;
        }
    }

    return places;
}

static void gui_arrange_put(GuiArrangeSlot *slot, RECT place)
{
    if (slot->kind == GuiArrangeSized) {
        slot->rect = place;
    } else if (slot->kind == GuiArrangeMoved) {
        slot->rect.right = place.left + (slot->rect.right - slot->rect.left);
        slot->rect.bottom = place.top + (slot->rect.bottom - slot->rect.top);
        slot->rect.left = place.left;
        slot->rect.top = place.top;
    }
}

uint32_t gui_arrange_cascade(RECT area, GuiArrangeSlot *slots, uint32_t count)
{
    uint32_t places = gui_arrange_count_places(slots, count);
    int32_t width = area.right - area.left;
    int32_t height = area.bottom - area.top;
    int32_t steps = height > 0 ? height / GUI_CASCADE_ROOM : 0;
    uint32_t behind = places;

    width -= steps * GUI_CASCADE_STEP;
    height -= steps * GUI_CASCADE_STEP;

    for (uint32_t i = 0U; i < count; i++) {
        if (slots[i].kind == GuiArrangeLeft) {
            continue;
        }

        behind--;

        int32_t offset = (int32_t) (behind % ((uint32_t) steps + 1U)) * GUI_CASCADE_STEP;
        RECT place;

        place.left = area.left + offset;
        place.top = area.top + offset;
        place.right = place.left + width;
        place.bottom = place.top + height;
        gui_arrange_put(&slots[i], place);
    }

    return places;
}

static uint32_t gui_arrange_whole_root(uint32_t value)
{
    uint32_t root = 0U;
    uint32_t odd = 1U;

    /* The first k odd numbers add up to k squared, so no product is needed that could overflow. */
    while (value >= odd) {
        value -= odd;
        odd += 2U;
        root++;
    }

    return root;
}

static RECT gui_arrange_tile_place(RECT area, uint32_t rows, uint32_t columns, uint32_t places,
                                   uint32_t n)
{
    uint32_t column = n / rows;
    uint32_t column_rows = rows;

    /* The windows beyond the full columns have no column of their own: the last one takes them. */
    if (column >= columns - 1U) {
        column = columns - 1U;
        column_rows = places - column * rows;
    }

    uint32_t row = n - column * rows;
    int32_t width = (area.right - area.left) / (int32_t) columns;
    int32_t height = (area.bottom - area.top) / (int32_t) column_rows;
    RECT place;

    place.left = area.left + (int32_t) column * width;
    place.top = area.top + (int32_t) row * height;
    place.right = place.left + width;
    place.bottom = place.top + height;

    return place;
}

uint32_t gui_arrange_tile(RECT area, bool horizontal, GuiArrangeSlot *slots, uint32_t count)
{
    uint32_t places = gui_arrange_count_places(slots, count);

    if (places == 0U) {
        return 0U;
    }

    uint32_t root = gui_arrange_whole_root(places);
    uint32_t rows = horizontal ? places / root : root;
    uint32_t columns = horizontal ? root : places / root;
    uint32_t n = 0U;

    for (uint32_t i = 0U; i < count; i++) {
        if (slots[i].kind != GuiArrangeLeft) {
            gui_arrange_put(&slots[i], gui_arrange_tile_place(area, rows, columns, places, n));
            n++;
        }
    }

    return places;
}

enum
{
    GuiArrangeAcross,
    GuiArrangeDown,
    GuiArrangeAxisCount
};

enum
{
    GuiArrangeBegin,
    GuiArrangeEnd
};

/* The best grade comes first, so that the smaller of two grades is the better one. */
typedef enum
{
    GuiArrangeGap,
    GuiArrangeClear,
    GuiArrangePartly,
    GuiArrangeNone
} GuiArrangeGrade;

typedef struct
{
    int32_t begin;
    int32_t end;
    int32_t centre;
} GuiArrangeSpan;

typedef struct
{
    GuiArrangeEntry *entries;
    uint32_t count;
} GuiArrangeWindows;

static int32_t *gui_arrange_side(RECT *rect, uint32_t axis, uint32_t side)
{
    if (axis == GuiArrangeAcross) {
        return side == GuiArrangeBegin ? &rect->left : &rect->right;
    }

    return side == GuiArrangeBegin ? &rect->top : &rect->bottom;
}

static int32_t gui_arrange_middle(int32_t first, int32_t second)
{
    int64_t sum = (int64_t) first + second;

    /* Shifting the magnitude cuts toward 0 and needs no 64-bit division. */
    return (int32_t) (sum < 0 ? -(-sum >> 1) : sum >> 1);
}

static GuiArrangeSpan gui_arrange_span(RECT rect, uint32_t axis)
{
    GuiArrangeSpan span;

    span.begin = *gui_arrange_side(&rect, axis, GuiArrangeBegin);
    span.end = *gui_arrange_side(&rect, axis, GuiArrangeEnd);
    span.centre = gui_arrange_middle(span.begin, span.end);

    return span;
}

static bool gui_arrange_overlap(RECT first, RECT second)
{
    for (uint32_t axis = 0U; axis < GuiArrangeAxisCount; axis++) {
        GuiArrangeSpan one = gui_arrange_span(first, axis);
        GuiArrangeSpan other = gui_arrange_span(second, axis);
        int32_t later_begin = one.begin > other.begin ? one.begin : other.begin;
        int32_t earlier_end = one.end < other.end ? one.end : other.end;

        if (later_begin >= earlier_end) {
            return false;
        }
    }

    return true;
}

static bool gui_arrange_lies_in(RECT inner, RECT outer)
{
    for (uint32_t axis = 0U; axis < GuiArrangeAxisCount; axis++) {
        GuiArrangeSpan in = gui_arrange_span(inner, axis);
        GuiArrangeSpan out = gui_arrange_span(outer, axis);

        if (in.begin < out.begin || in.end > out.end) {
            return false;
        }
    }

    return true;
}

/* Tells whether rect overlaps a window that does not cover, other than the two left out. */
static bool gui_arrange_blocked(const GuiArrangeWindows *windows, RECT rect,
                                const GuiArrangeEntry *skip_first,
                                const GuiArrangeEntry *skip_second)
{
    for (uint32_t i = 0U; i < windows->count; i++) {
        const GuiArrangeEntry *entry = &windows->entries[i];

        if (entry == skip_first || entry == skip_second || entry->covers) {
            continue;
        }
        if (gui_arrange_overlap(rect, entry->rect)) {
            return true;
        }
    }

    return false;
}

static bool gui_arrange_in_trouble(const GuiArrangeWindows *windows, const GuiArrangeEntry *a,
                                   const GuiArrangeEntry *b)
{
    return gui_arrange_blocked(windows, a->rect, a, b) ||
           gui_arrange_blocked(windows, b->rect, a, b);
}

static bool gui_arrange_clearly_before(GuiArrangeSpan first, GuiArrangeSpan second)
{
    return first.end < second.centre && second.begin > first.centre;
}

static bool gui_arrange_settles_b_begin(GuiArrangeSpan a, GuiArrangeSpan b)
{
    return a.end > b.centre && b.begin > a.centre;
}

static bool gui_arrange_settles_a_end(GuiArrangeSpan a, GuiArrangeSpan b)
{
    /* Only a window with less than two pixels here can fail to begin before its own centre. */
    return a.begin < a.centre && a.end < b.centre;
}

static GuiArrangeGrade gui_arrange_grade(GuiArrangeSpan a, GuiArrangeSpan b)
{
    if (a.end < b.begin || b.end < a.begin) {
        return GuiArrangeGap;
    }
    if (gui_arrange_clearly_before(a, b) || gui_arrange_clearly_before(b, a)) {
        return GuiArrangeClear;
    }
    if (gui_arrange_settles_b_begin(a, b) || gui_arrange_settles_a_end(a, b)) {
        return GuiArrangePartly;
    }

    return GuiArrangeNone;
}

static void gui_arrange_settle_partly(GuiArrangeEntry *a, GuiArrangeEntry *b)
{
    for (uint32_t axis = 0U; axis < GuiArrangeAxisCount; axis++) {
        GuiArrangeSpan span_a = gui_arrange_span(a->rect, axis);
        GuiArrangeSpan span_b = gui_arrange_span(b->rect, axis);

        if (gui_arrange_settles_b_begin(span_a, span_b)) {
            b->settled[axis][GuiArrangeBegin] = true;
        }
        if (gui_arrange_settles_a_end(span_a, span_b)) {
            a->settled[axis][GuiArrangeEnd] = true;
        }
    }
}

/* old_a and old_b are the rects from before the parting, not from before this direction. */
static void gui_arrange_meet(const GuiArrangeWindows *windows, GuiArrangeEntry *a,
                             GuiArrangeEntry *b, uint32_t axis, RECT old_a, RECT old_b)
{
    int32_t centre_a = gui_arrange_span(old_a, axis).centre;
    int32_t centre_b = gui_arrange_span(old_b, axis).centre;
    /* Equal centres are the one point in which the two directions differ. */
    bool a_first = axis == GuiArrangeAcross ? centre_b >= centre_a : centre_b > centre_a;
    uint32_t side_of_a = a_first ? GuiArrangeEnd : GuiArrangeBegin;
    uint32_t side_of_b = a_first ? GuiArrangeBegin : GuiArrangeEnd;
    int32_t *place_a = gui_arrange_side(&a->rect, axis, side_of_a);
    int32_t *place_b = gui_arrange_side(&b->rect, axis, side_of_b);
    bool a_was_settled = a->settled[axis][side_of_a];
    bool b_was_settled = b->settled[axis][side_of_b];

    a->settled[axis][side_of_a] = true;
    b->settled[axis][side_of_b] = true;

    if (a_was_settled && b_was_settled) {
        return;
    }
    if (a_was_settled) {
        *place_b = *place_a;
        return;
    }
    if (b_was_settled) {
        *place_a = *place_b;
        return;
    }

    const int32_t places[3] = {gui_arrange_middle(*place_a, *place_b), *place_a, *place_b};

    for (uint32_t i = 0U; i < 3U; i++) {
        /* Only the first try builds on what has already met across. */
        if (i > 0U) {
            a->rect = old_a;
            b->rect = old_b;
        }
        *place_a = places[i];
        *place_b = places[i];
        if (!gui_arrange_in_trouble(windows, a, b)) {
            return;
        }
    }
}

static void gui_arrange_part(const GuiArrangeWindows *windows, GuiArrangeEntry *a,
                             GuiArrangeEntry *b)
{
    RECT old_a = a->rect;
    RECT old_b = b->rect;
    GuiArrangeGrade grades[GuiArrangeAxisCount];
    GuiArrangeGrade best = GuiArrangeNone;

    for (uint32_t axis = 0U; axis < GuiArrangeAxisCount; axis++) {
        grades[axis] =
            gui_arrange_grade(gui_arrange_span(old_a, axis), gui_arrange_span(old_b, axis));
        if (grades[axis] < best) {
            best = grades[axis];
        }
    }

    /* Windows that only touch are parted already. */
    if (best != GuiArrangeGap && !gui_arrange_overlap(old_a, old_b)) {
        return;
    }

    if (best == GuiArrangePartly) {
        gui_arrange_settle_partly(a, b);
    }

    for (uint32_t axis = 0U; axis < GuiArrangeAxisCount; axis++) {
        if (grades[axis] == best) {
            gui_arrange_meet(windows, a, b, axis, old_a, old_b);
        }
    }
}

static void gui_arrange_first_round(const GuiArrangeWindows *windows, GuiArrangeEntry *a,
                                    GuiArrangeEntry *b)
{
    if (!gui_arrange_overlap(a->rect, b->rect)) {
        return;
    }

    if (gui_arrange_lies_in(a->rect, b->rect)) {
        b->covers = true;
    } else if (gui_arrange_lies_in(b->rect, a->rect)) {
        a->covers = true;
    } else {
        gui_arrange_part(windows, a, b);
    }
}

static void gui_arrange_later_round(const GuiArrangeWindows *windows, GuiArrangeEntry *a,
                                    GuiArrangeEntry *b)
{
    if (a->covers || b->covers) {
        return;
    }

    GuiArrangeEntry old_a = *a;
    GuiArrangeEntry old_b = *b;

    gui_arrange_part(windows, a, b);
    if (gui_arrange_in_trouble(windows, a, b)) {
        *a = old_a;
        *b = old_b;
    }
}

static void gui_arrange_grow(const GuiArrangeWindows *windows, GuiArrangeEntry *entry,
                             uint32_t axis, RECT area)
{
    for (uint32_t side = GuiArrangeBegin; side <= GuiArrangeEnd; side++) {
        RECT grown = entry->rect;

        *gui_arrange_side(&grown, axis, side) = *gui_arrange_side(&area, axis, side);
        if (!gui_arrange_blocked(windows, grown, entry, NULL)) {
            entry->rect = grown;
        }
    }
}

/*
 * Every pair is looked at three times: at first, and then once from either side
 * in the reach of the others. An edge that has met another keeps its place, so
 * the order decides, and all of it is what programs see (PROVISIONAL but for the
 * layouts of Q80SHL).
 */
void gui_arrange_layout(GuiArrangeEntry *entries, uint32_t count, RECT area)
{
    GuiArrangeWindows windows = {entries, count};

    for (uint32_t round = 0U; round < 3U; round++) {
        for (uint32_t i = 0U; i < count; i++) {
            for (uint32_t j = i + 1U; j < count; j++) {
                GuiArrangeEntry *earlier = &entries[i];
                GuiArrangeEntry *later = &entries[j];

                if (round == 0U) {
                    gui_arrange_first_round(&windows, earlier, later);
                } else if (round == 1U) {
                    gui_arrange_later_round(&windows, earlier, later);
                } else {
                    gui_arrange_later_round(&windows, later, earlier);
                }
            }
        }
    }

    for (uint32_t i = 0U; i < count; i++) {
        /* A side that has grown can block a later one, so down has to come before across. */
        gui_arrange_grow(&windows, &entries[i], GuiArrangeDown, area);
        gui_arrange_grow(&windows, &entries[i], GuiArrangeAcross, area);
    }
}

static int32_t row_of(POINT place, int32_t height)
{
    return (height - place.y + GUI_MINIMIZED_HEIGHT / 2) / GUI_MINIMIZED_HEIGHT;
}

bool gui_arrange_icon_first(POINT a, POINT b, int32_t height)
{
    int32_t row_a = row_of(a, height);
    int32_t row_b = row_of(b, height);

    return row_a != row_b ? row_a < row_b : a.x < b.x;
}

POINT gui_arrange_icon_place(RECT area, uint32_t index)
{
    int32_t columns = (area.right - area.left) / GUI_MINIMIZED_WIDTH;

    if (columns < 1) {
        columns = 1;
    }

    return (POINT) {area.left + (int32_t) index % columns * GUI_MINIMIZED_WIDTH,
                    area.bottom - ((int32_t) index / columns + 1) * GUI_MINIMIZED_HEIGHT};
}
