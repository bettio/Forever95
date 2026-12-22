/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_mdi.h"

#include "gui_arrange.h"
#include "gui_frame.h"

/* How many pixels a client's scroll bars move its children by for one unit. */
#define SCROLL_UNIT 8

static int32_t gui_mdi_units(int32_t pixels)
{
    int32_t units = pixels / SCROLL_UNIT;
    int32_t rest = pixels % SCROLL_UNIT;

    if (rest > 0) {
        units++;
    } else if (rest < 0) {
        units--;
    }

    return units;
}

static int32_t gui_mdi_min(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static int32_t gui_mdi_max(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

static GuiMdiBar gui_mdi_bar(bool allowed, int32_t start, int32_t end, int32_t side)
{
    GuiMdiBar bar;

    if (end == side) {
        end -= SCROLL_UNIT;
    }

    /* Children may lie far apart on both sides, so the length may not fit in 32 bits. */
    bar.shown = allowed && (int64_t) end - start > side;
    bar.min = gui_mdi_units(start);
    bar.max = gui_mdi_units(end);
    bar.page = gui_mdi_units(side);

    return bar;
}

static GuiMdiBars gui_mdi_flat_empty_bars(int32_t width, int32_t height, RECT children)
{
    GuiMdiBars bars = {0};
    bool at_corner = children.left == 0 && children.top == 0;

    if (at_corner && children.right == width && children.bottom == height) {
        return bars;
    }

    bars.across = gui_mdi_bar(false, 0, width, width);
    bars.down = gui_mdi_bar(false, 0, height, height);

    return bars;
}

static GuiMdiBars gui_mdi_flat_bars(int32_t width, int32_t height, RECT children, bool across,
                                    bool down)
{
    /* Children can lie so far apart that the distance does not fit in 32 bits. */
    int64_t children_width = (int64_t) children.right - children.left;
    int64_t children_height = (int64_t) children.bottom - children.top;
    int32_t width_beside_bar = width - GUI_SCROLL_SIZE;
    int32_t height_above_bar = height - GUI_SCROLL_SIZE;
    bool across_strip =
        across && children_width > (down && children_height > height ? width_beside_bar : width);
    int32_t seen_height = across_strip ? height_above_bar : height;
    bool down_strip = down && children_height > seen_height;
    int32_t seen_width = down_strip ? width_beside_bar : width;
    GuiMdiBars bars = {.across = gui_mdi_bar(across, children.left, children.right, seen_width),
                       .down = gui_mdi_bar(down, children.top, children.bottom, seen_height)};

    return bars;
}

GuiMdiBars gui_mdi_bars(int32_t width, int32_t height, RECT children, bool across, bool down)
{
    GuiMdiBars bars = {0};
    bool empty = children.right <= children.left || children.bottom <= children.top;
    bool past_sides = children.left < 0 || children.right > width;
    bool past_ends = children.top < 0 || children.bottom > height;

    /* Programs can ask for the numbers of a client without area too, and those differ. */
    if (width <= 0 || height <= 0) {
        if (empty) {
            return gui_mdi_flat_empty_bars(width, height, children);
        }
        return gui_mdi_flat_bars(width, height, children, across, down);
    }
    if (empty || (!past_sides && !past_ends)) {
        return bars;
    }

    /* A horizontal bar would hide the children's lowest pixels, which calls for a vertical one. */
    bool covered = across && past_sides && children.bottom > height - GUI_SCROLL_SIZE;
    bool down_strip = down && (past_ends || covered);
    bool across_strip = across && (past_sides || down_strip);
    int32_t left_width = down_strip ? width - GUI_SCROLL_SIZE : width;
    int32_t left_height = across_strip ? height - GUI_SCROLL_SIZE : height;
    int32_t area_width = left_width;
    int32_t area_height = left_height;

    /*
     * Children that end exactly at the client's bottom, as tiled ones do, are
     * measured against all of it (PROVISIONAL), which programs can see.
     */
    if (across && down && past_sides && !past_ends && children.bottom == height &&
        height > GUI_SCROLL_SIZE) {
        area_width = width;
        area_height = height;
    }

    RECT range = children;

    /* An area without one of its sides is empty, so it must not widen the other range either. */
    if (area_width > 0 && area_height > 0) {
        range.left = gui_mdi_min(range.left, 0);
        range.top = gui_mdi_min(range.top, 0);
        range.right = gui_mdi_max(range.right, area_width);
        range.bottom = gui_mdi_max(range.bottom, area_height);
    }

    bars.across = gui_mdi_bar(across, range.left, range.right, left_width);
    bars.down = gui_mdi_bar(down, range.top, range.bottom, left_height);

    return bars;
}

RECT gui_mdi_default_place(int32_t width, int32_t height, uint32_t placed)
{
    /* A height below 0 must still give the one place that is always there. */
    int32_t usable_height = height > 0 ? height : 0;
    int32_t places = 1 + usable_height / (3 * GUI_CASCADE_STEP);
    int32_t place = (int32_t) (placed % (uint32_t) places);
    int32_t free_before = place * GUI_CASCADE_STEP;
    int32_t free_after = (places - 1 - place) * GUI_CASCADE_STEP;
    RECT result = {.left = free_before,
                   .top = free_before,
                   .right = width - free_after,
                   .bottom = height - free_after};

    return result;
}

/* A page of 0 gives -1 on purpose: the page's move then goes one unit the other way. */
static int64_t gui_mdi_page_move(const GuiScrollBar *bar)
{
    return (int64_t) bar->page - 1;
}

/* The program's range and page can put the last position outside 32 bits, so it stops there. */
static int32_t gui_mdi_last_position(const GuiScrollBar *bar)
{
    int64_t last = (int64_t) bar->max - gui_mdi_page_move(bar);

    if (last > INT32_MAX) {
        return INT32_MAX;
    }
    if (last < INT32_MIN) {
        return INT32_MIN;
    }

    return (int32_t) last;
}

static int64_t gui_mdi_code_move(const GuiScrollBar *bar, uint32_t code)
{
    bool back = code == GUI_SB_LINEUP || code == GUI_SB_PAGEUP;
    int64_t units = 0;

    if (code == GUI_SB_LINEUP || code == GUI_SB_LINEDOWN) {
        units = (GUI_CAPTION_ZONE + SCROLL_UNIT - 1) / SCROLL_UNIT;
    } else if (code == GUI_SB_PAGEUP || code == GUI_SB_PAGEDOWN) {
        units = gui_mdi_page_move(bar);
    }

    return back ? -units : units;
}

/* Positions are 64 bits wide here because the program can set any range and page. */
static int32_t gui_mdi_keep_inside(const GuiScrollBar *bar, int64_t position)
{
    int32_t last = gui_mdi_last_position(bar);

    /* The last position can lie before min, so only a position before min may end at min. */
    if (position < bar->min) {
        return bar->min;
    }

    return position > last ? last : (int32_t) position;
}

int32_t gui_mdi_scrolled(const GuiScrollBar *bar, uint32_t code, int32_t thumb)
{
    if (code == GUI_SB_THUMBPOSITION) {
        return gui_mdi_keep_inside(bar, thumb);
    }
    if (code == GUI_SB_TOP) {
        /* Even min is past the last position when the page is larger than the range. */
        return gui_mdi_keep_inside(bar, bar->min);
    }
    if (code == GUI_SB_BOTTOM) {
        return gui_mdi_keep_inside(bar, gui_mdi_last_position(bar));
    }

    int64_t move = gui_mdi_code_move(bar, code);
    bool by_page = code == GUI_SB_PAGEUP || code == GUI_SB_PAGEDOWN;

    /* A page of one unit moves the bar by none, but it still has to end inside the range. */
    if (move == 0 && !by_page) {
        return bar->pos;
    }

    return gui_mdi_keep_inside(bar, bar->pos + move);
}

void gui_mdi_line_text(char *out, uint32_t line, const char *title)
{
    uint32_t length = 0;

    out[length++] = '&';
    out[length++] = (char) ('1' + line);
    out[length++] = ' ';
    /* The last character may be an & and take two places: the line has room for both. */
    while (*title != '\0' && length < GUI_MDI_LINE_SIZE - 2U) {
        if (*title == '&') {
            out[length++] = '&';
        }
        out[length++] = *title++;
    }
    out[length] = '\0';
}

/* @p text put after @p length characters of @p out, up to @p most in all; how many there are then.
 */
static uint32_t add_text(char *out, uint32_t length, uint32_t most, const char *text)
{
    while (*text != '\0' && length < most) {
        out[length++] = *text++;
    }
    out[length] = '\0';

    return length;
}

void gui_mdi_frame_title(char *out, const char *own, const char *child)
{
    const uint32_t most = GUI_MDI_TITLE_SIZE - 1U;
    uint32_t length = add_text(out, 0, most, own);

    /* Without room for the brackets there is none for the child's title either. */
    if (length == 0 || *child == '\0' || length + 5U > most) {
        return;
    }
    length = add_text(out, length, most, " - [");
    length = add_text(out, length, most - 1U, child);
    (void) add_text(out, length, most, "]");
}
