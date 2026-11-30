/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where a large-icon list view puts each item, as Windows 95's desktop
 * placed My Computer and the Recycle Bin (run 9's SHOTSD, SD:26-30): a grid
 * of 75-pixel cells filled down, then across; in each, a 48x36 icon cell 13
 * pixels in, the 32x32 icon 8 across and 2 down inside it; the label box 2
 * pixels under the icon cell, as wide as its widest line and 3 pixels each
 * side, 13 pixels a line and 2 more, centred on the icon cell. Pure, so the
 * host tests it; the view that measures the text with its font breaks the
 * lines.
 */

#ifndef ICON_LAYOUT_H
#define ICON_LAYOUT_H

#include <stdbool.h>
#include <stdint.h>

#define ICON_LAYOUT_GRID 75
#define ICON_LAYOUT_CELL_LEFT 13
#define ICON_LAYOUT_CELL_WIDTH 48
#define ICON_LAYOUT_CELL_HEIGHT 36
#define ICON_LAYOUT_ICON_X 8
#define ICON_LAYOUT_ICON_Y 2
#define ICON_LAYOUT_ICON_SIZE 32
#define ICON_LAYOUT_LABEL_GAP 2
#define ICON_LAYOUT_LINE_HEIGHT 13
/* The text's origin inside the label box; MS Sans Serif's capitals start their ink a pixel later
 * (D01). */
#define ICON_LAYOUT_LABEL_PAD 2
/*
 * The widest a label's line may be before it breaks: 71, the grid less the
 * pads (R11 §8: W71 stayed one line, W72 broke into two).
 */
#define ICON_LAYOUT_TEXT_MAX (ICON_LAYOUT_GRID - 2 * ICON_LAYOUT_LABEL_PAD)
/* The most lines a label is laid out on. */
#define ICON_LAYOUT_LINES 8

typedef struct IconLayoutRect
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} IconLayoutRect;

typedef struct IconLayoutPlace
{
    /* LVIR_ICON's rectangle, the icon cell. */
    IconLayoutRect cell;
    /* The 32x32 icon itself. */
    IconLayoutRect icon;
    /* LVIR_LABEL's, the box the label's lines are written in. */
    IconLayoutRect label;
    /* LVIR_BOUNDS', the two together. */
    IconLayoutRect bounds;
} IconLayoutPlace;

/* An icon's corner, as LVM_GETITEMPOSITION answers it: the grid cell + (21, 2). */
#define ICON_LAYOUT_SLOT_X (ICON_LAYOUT_CELL_LEFT + ICON_LAYOUT_ICON_X)
#define ICON_LAYOUT_SLOT_Y ICON_LAYOUT_ICON_Y

typedef struct IconLayoutPoint
{
    int32_t x;
    int32_t y;
} IconLayoutPoint;

/**
 * @brief Line up Icons (SD5:4-89; R11 §8): each icon's corner to its nearest
 *        slot on each axis, 37 pixels past a slot rounding down and 38 up
 *
 * Two that meet in one slot: on the desktop (@p columns_first) the later
 * keeps it and the earlier goes a column left (SD5:21-22, 65-66); in a
 * folder each in list order takes its slot and a later one goes a column
 * right, past the window's columns if need be (SW17:17-28). Which rule
 * Windows 95 follows for the desktop is open (PROVISIONAL). A slot left of
 * the first is not taken: the next on the right is.
 *
 * @param corners Each icon's corner now; @p out each one's after, @p count of each
 */
void icon_layout_snap(const IconLayoutPoint *corners, uint32_t count, bool columns_first,
                      IconLayoutPoint *out);

/**
 * @brief The first cell, in the view's fill order, that no corner in @p taken
 *        lies in: where an item made while others are placed goes (SW17:81-87)
 */
void icon_layout_first_free(const IconLayoutPoint *taken, uint32_t count, bool columns_first,
                            int32_t extent, int32_t *x_out, int32_t *y_out);

/* One line of a label: where in its text it starts and how long it is. */
typedef struct IconLayoutLine
{
    uint32_t start;
    uint32_t length;
} IconLayoutLine;

/* The width a font gives @p length bytes of @p text. */
typedef int32_t (*icon_layout_width_t)(const char *text, uint32_t length, void *context);

/**
 * @brief A label's lines, as Windows 95 wraps them (R11 §8, SHOTSD4): word by
 *        word, as many on a line as fit ICON_LAYOUT_TEXT_MAX, on as many lines
 *        as it takes; a word wider than a line alone on its own, unbroken
 *
 * @param[out] widest_out The widest line, ICON_LAYOUT_TEXT_MAX at most
 * @return how many lines, at least one, at most @p capacity
 */
uint32_t icon_layout_wrap(const char *text, icon_layout_width_t width, void *context,
                          IconLayoutLine *lines, uint32_t capacity, int32_t *widest_out);

/** @brief The top left of item @p index's grid cell in a view @p height pixels high */
void icon_layout_grid(uint32_t index, int32_t height, int32_t *x_out, int32_t *y_out);

/**
 * @brief The top left of item @p index's grid cell filled across, then down,
 *        in a view @p width pixels wide (a folder window: SV4:29-58)
 */
void icon_layout_rows(uint32_t index, int32_t width, int32_t *x_out, int32_t *y_out);

/*
 * Small icons and list (SW4:49-64, 110-124; SW13:133-171): 17-pixel items,
 * the 16x16 icon at the item's corner, the label from 16 and as wide as its
 * text and 4. Small icons keep the large icons' arrangement, scaled, 75
 * across to 112 and 75 down to 17; a list's columns are as wide as its
 * widest name and 28, filled down.
 */
#define ICON_LAYOUT_SMALL_COLUMN 112
#define ICON_LAYOUT_SMALL_ROW 17
/*
 * The list view's columns leave room for its horizontal scroll bar, shown or
 * not: the Open box's 134-pixel list holds 6 rows (99F:745-760, its shot
 * Q99F03 without a scroll bar), a folder window's 271 holds 15.
 */
#define ICON_LAYOUT_LIST_SCROLL 16
#define ICON_LAYOUT_SMALL_ICON 16
#define ICON_LAYOUT_SMALL_LABEL_PAD 4
#define ICON_LAYOUT_LIST_EXTRA 28

/** @brief Item @p index's corner in small icons, in a view @p width pixels wide */
void icon_layout_small_grid(uint32_t index, int32_t width, int32_t *x_out, int32_t *y_out);

/**
 * @brief Item @p index's corner in a list @p height pixels high whose
 *        columns are @p column wide
 */
void icon_layout_list_grid(uint32_t index, int32_t height, int32_t column, int32_t *x_out,
                           int32_t *y_out);

/**
 * @brief A small icon's or a list item's rectangles, its corner at @p x, @p y:
 *        LVIR_ICON the icon's 16 by the row's 17, LVIR_LABEL from 16
 */
void icon_layout_place_small(int32_t x, int32_t y, int32_t text_width, IconLayoutPlace *out);

/**
 * @brief An item's rectangles, its grid cell's top left at @p x, @p y
 *
 * @param text_width The widest line of its label, in pixels
 * @param lines How many lines the label takes, at least one
 */
void icon_layout_place(int32_t x, int32_t y, int32_t text_width, uint32_t lines,
                       IconLayoutPlace *out);

#endif
