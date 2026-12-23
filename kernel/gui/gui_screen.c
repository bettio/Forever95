/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_screen.h"

#include "gui_region.h"

static int32_t screen_width = GUI_SCREEN_BOOT_WIDTH;
static int32_t screen_height = GUI_SCREEN_BOOT_HEIGHT;

void gui_screen_set(int32_t width, int32_t height)
{
    if (width > 0 && height > 0) {
        screen_width = width;
        screen_height = height;
    }
}

int32_t gui_screen_width(void)
{
    return screen_width;
}

int32_t gui_screen_height(void)
{
    return screen_height;
}

RECT gui_screen_rect(void)
{
    RECT screen = {0, 0, screen_width, screen_height};

    return screen;
}

typedef struct
{
    int32_t first;
    int32_t end;
} Span;

static int32_t span_length(Span span)
{
    return span.end - span.first;
}

static Span span_shift(Span span, int32_t distance)
{
    Span shifted = {span.first + distance, span.end + distance};

    return shifted;
}

static Span span_move_with_area(Span span, Span from, Span to)
{
    int32_t length = span_length(from);
    int32_t distance = to.first - from.first;

    if (length > 0) {
        int32_t growth = span_length(to) - length;

        distance += (span.first * growth + length / 2) / length;
    }

    return span_shift(span, distance);
}

static Span span_bring_inside(Span span, Span area)
{
    if (span_length(span) > span_length(area)) {
        return area;
    }
    if (span.end > area.end) {
        return span_shift(span, area.end - span.end);
    }
    if (span.first < area.first) {
        return span_shift(span, area.first - span.first);
    }

    return span;
}

static bool span_can_cover(Span span, Span moved, Span from, Span to)
{
    return span_length(span) >= span_length(from) && span_length(to) > span_length(from) &&
           moved.first <= to.first;
}

RECT gui_screen_replace(RECT rect, RECT from, RECT to)
{
    Span across = {rect.left, rect.right};
    Span down = {rect.top, rect.bottom};
    Span from_across = {from.left, from.right};
    Span from_down = {from.top, from.bottom};
    Span to_across = {to.left, to.right};
    Span to_down = {to.top, to.bottom};
    Span new_across = span_move_with_area(across, from_across, to_across);
    Span new_down = span_move_with_area(down, from_down, to_down);

    /* A window that filled the old area should fill the new one, so both directions must agree. */
    if (span_can_cover(across, new_across, from_across, to_across) &&
        span_can_cover(down, new_down, from_down, to_down)) {
        new_across.end = to.right + span_length(across) - span_length(from_across);
        new_down.end = to.bottom + span_length(down) - span_length(from_down);
    } else {
        new_across = span_bring_inside(new_across, to_across);
        new_down = span_bring_inside(new_down, to_down);
    }

    RECT placed = {new_across.first, new_down.first, new_across.end, new_down.end};

    return placed;
}

static bool span_fills(Span span, Span area)
{
    return span.first <= area.first && span_length(span) >= span_length(area);
}

static RECT rect_inset(RECT rect, int32_t distance)
{
    RECT inset = {rect.left + distance, rect.top + distance, rect.right - distance,
                  rect.bottom - distance};

    return inset;
}

RECT gui_screen_maximized(RECT asked, RECT work, bool captioned)
{
    if (!captioned) {
        return asked;
    }

    Span asked_across = {asked.left, asked.right};
    Span work_across = {work.left, work.right};

    if (!span_fills(asked_across, work_across)) {
        return asked;
    }

    Span asked_down = {asked.top, asked.bottom};
    Span work_down = {work.top, work.bottom};

    if (!span_fills(asked_down, work_down)) {
        return asked;
    }

    /* A bar at the left may already be counted in asked.left, so the top tells the border then. */
    int32_t border = work.left == 0 ? asked.left : asked.top;

    return rect_inset(work, border);
}
