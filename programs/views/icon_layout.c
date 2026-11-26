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
    uint32_t rows =
        height >= ICON_LAYOUT_SMALL_ROW ? (uint32_t) (height / ICON_LAYOUT_SMALL_ROW) : 1U;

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
