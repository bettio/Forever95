/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "icon_layout.h"

void icon_layout_grid(uint32_t index, int32_t height, int32_t *x_out, int32_t *y_out)
{
    uint32_t rows = height >= ICON_LAYOUT_GRID ? (uint32_t) (height / ICON_LAYOUT_GRID) : 1U;

    *x_out = (int32_t) (index / rows) * ICON_LAYOUT_GRID;
    *y_out = (int32_t) (index % rows) * ICON_LAYOUT_GRID;
}

void icon_layout_rows(uint32_t index, int32_t width, int32_t *x_out, int32_t *y_out)
{
    uint32_t columns = width >= ICON_LAYOUT_GRID ? (uint32_t) (width / ICON_LAYOUT_GRID) : 1U;

    *x_out = (int32_t) (index % columns) * ICON_LAYOUT_GRID;
    *y_out = (int32_t) (index / columns) * ICON_LAYOUT_GRID;
}

void icon_layout_small_grid(uint32_t index, int32_t width, int32_t *x_out, int32_t *y_out)
{
    int32_t x;
    int32_t y;

    icon_layout_rows(index, width, &x, &y);
    *x_out = x / ICON_LAYOUT_GRID * ICON_LAYOUT_SMALL_COLUMN;
    *y_out = y / ICON_LAYOUT_GRID * ICON_LAYOUT_SMALL_ROW;
}

void icon_layout_list_grid(uint32_t index, int32_t height, int32_t column, int32_t *x_out,
                           int32_t *y_out)
{
    int32_t room = height - ICON_LAYOUT_LIST_SCROLL;
    uint32_t rows = room >= ICON_LAYOUT_SMALL_ROW ? (uint32_t) (room / ICON_LAYOUT_SMALL_ROW) : 1U;

    *x_out = (int32_t) (index / rows) * column;
    *y_out = (int32_t) (index % rows) * ICON_LAYOUT_SMALL_ROW;
}

void icon_layout_place_small(int32_t x, int32_t y, int32_t text_width, IconLayoutPlace *out)
{
    int32_t label_left = x + ICON_LAYOUT_SMALL_ICON;
    int32_t bottom = y + ICON_LAYOUT_SMALL_ROW;

    out->cell = (IconLayoutRect) {x, y, label_left, bottom};
    out->icon = (IconLayoutRect) {x, y, x + ICON_LAYOUT_SMALL_ICON, y + ICON_LAYOUT_SMALL_ICON};
    out->label = (IconLayoutRect) {label_left, y,
                                   label_left + text_width + ICON_LAYOUT_SMALL_LABEL_PAD, bottom};
    out->bounds = (IconLayoutRect) {x, y, out->label.right, bottom};
}

/* The slot an axis rounds to: 37 past a slot down, 38 up. */
static int32_t snap_axis(int32_t at, int32_t first)
{
    int32_t past = at - first + ICON_LAYOUT_GRID / 2;

    return past < 0 ? -((-past + ICON_LAYOUT_GRID - 1) / ICON_LAYOUT_GRID)
                    : past / ICON_LAYOUT_GRID;
}

static bool slot_taken(const IconLayoutPoint *slots, const bool *placed, uint32_t count,
                       IconLayoutPoint slot)
{
    for (uint32_t index = 0; index < count; index++) {
        if (placed[index] && slots[index].x == slot.x && slots[index].y == slot.y) {
            return true;
        }
    }

    return false;
}

void icon_layout_snap(const IconLayoutPoint *corners, uint32_t count, bool columns_first,
                      IconLayoutPoint *out)
{
    /* Slots by column and row, and which items have one. */
    IconLayoutPoint slots[256];
    bool placed[256];

    if (count > 256) {
        count = 256;
    }
    for (uint32_t index = 0; index < count; index++) {
        placed[index] = false;
    }
    for (uint32_t step = 0; step < count; step++) {
        uint32_t index = columns_first ? count - 1 - step : step;
        IconLayoutPoint slot = {snap_axis(corners[index].x, ICON_LAYOUT_SLOT_X),
                                snap_axis(corners[index].y, ICON_LAYOUT_SLOT_Y)};
        int32_t move = columns_first ? -1 : 1;

        if (slot.x < 0) {
            slot.x = 0;
        }
        if (slot.y < 0) {
            slot.y = 0;
        }
        while (slot_taken(slots, placed, count, slot)) {
            if (slot.x + move < 0) {
                move = 1;
            }
            slot.x += move;
        }
        slots[index] = slot;
        placed[index] = true;
    }
    for (uint32_t index = 0; index < count; index++) {
        out[index].x = ICON_LAYOUT_SLOT_X + slots[index].x * ICON_LAYOUT_GRID;
        out[index].y = ICON_LAYOUT_SLOT_Y + slots[index].y * ICON_LAYOUT_GRID;
    }
}

void icon_layout_first_free(const IconLayoutPoint *taken, uint32_t count, bool columns_first,
                            int32_t extent, int32_t *x_out, int32_t *y_out)
{
    for (uint32_t cell = 0;; cell++) {
        int32_t x;
        int32_t y;
        bool free_cell = true;

        if (columns_first) {
            icon_layout_grid(cell, extent, &x, &y);
        } else {
            icon_layout_rows(cell, extent, &x, &y);
        }
        for (uint32_t index = 0; index < count && free_cell; index++) {
            free_cell = !(taken[index].x >= x && taken[index].x < x + ICON_LAYOUT_GRID &&
                          taken[index].y >= y && taken[index].y < y + ICON_LAYOUT_GRID);
        }
        if (free_cell) {
            *x_out = x;
            *y_out = y;
            return;
        }
    }
}

uint32_t icon_layout_wrap(const char *text, icon_layout_width_t width, void *context,
                          IconLayoutLine *lines, uint32_t capacity, int32_t *widest_out)
{
    uint32_t length = 0;
    uint32_t start = 0;
    uint32_t count = 0;
    int32_t widest = 0;

    while (text[length] != '\0') {
        length++;
    }
    while (count < capacity && (start < length || count == 0)) {
        uint32_t end = start;
        uint32_t fits = start;

        /* Word by word: the line ends after the last word that keeps it within the limit. */
        while (end < length) {
            uint32_t word_end = end;

            while (word_end < length && text[word_end] == ' ') {
                word_end++;
            }
            while (word_end < length && text[word_end] != ' ') {
                word_end++;
            }
            if (fits > start &&
                width(text + start, word_end - start, context) > ICON_LAYOUT_TEXT_MAX) {
                break;
            }
            fits = word_end;
            end = word_end;
            if (width(text + start, fits - start, context) > ICON_LAYOUT_TEXT_MAX) {
                break;
            }
        }
        if (count + 1 == capacity) {
            fits = length;
        }

        int32_t line_width = width(text + start, fits - start, context);

        lines[count].start = start;
        lines[count].length = fits - start;
        if (line_width > widest) {
            widest = line_width;
        }
        count++;
        start = fits;
        while (start < length && text[start] == ' ') {
            start++;
        }
    }
    *widest_out = widest > ICON_LAYOUT_TEXT_MAX ? ICON_LAYOUT_TEXT_MAX : widest;

    return count;
}

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

static int32_t larger(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

void icon_layout_place(int32_t x, int32_t y, int32_t text_width, uint32_t lines,
                       IconLayoutPlace *out)
{
    int32_t cell_left = x + ICON_LAYOUT_CELL_LEFT;
    int32_t middle = cell_left + ICON_LAYOUT_CELL_WIDTH / 2;
    int32_t label_width = text_width + 2 * ICON_LAYOUT_LABEL_PAD;
    int32_t label_top = y + ICON_LAYOUT_CELL_HEIGHT + ICON_LAYOUT_LABEL_GAP;
    int32_t label_left = middle - label_width / 2;

    if (lines == 0) {
        lines = 1;
    }

    out->cell = (IconLayoutRect) {cell_left, y, cell_left + ICON_LAYOUT_CELL_WIDTH,
                                  y + ICON_LAYOUT_CELL_HEIGHT};
    out->icon = (IconLayoutRect) {cell_left + ICON_LAYOUT_ICON_X, y + ICON_LAYOUT_ICON_Y,
                                  cell_left + ICON_LAYOUT_ICON_X + ICON_LAYOUT_ICON_SIZE,
                                  y + ICON_LAYOUT_ICON_Y + ICON_LAYOUT_ICON_SIZE};
    out->label = (IconLayoutRect) {label_left, label_top, label_left + label_width,
                                   label_top + (int32_t) lines * ICON_LAYOUT_LINE_HEIGHT + 2};
    out->bounds = (IconLayoutRect) {smaller(out->cell.left, out->label.left), out->cell.top,
                                    larger(out->cell.right, out->label.right), out->label.bottom};
}
