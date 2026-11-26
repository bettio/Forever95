/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "icon_layout.h"

static bool same(IconLayoutRect a, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return a.left == left && a.top == top && a.right == right && a.bottom == bottom;
}

/* SHOTSD's two desktop items (SD:27-30): their LVIR rectangles, and the second's grid cell. */
static void test_desktop(void)
{
    IconLayoutPlace place;
    int32_t x;
    int32_t y;

    /* "My Computer" is 62 pixels wide in MS Sans Serif 8, "Recycle Bin" 57. */
    icon_layout_grid(0, 452, &x, &y);
    icon_layout_place(x, y, 62, 1, &place);
    host_expect("My Computer's bounds", same(place.bounds, 4, 0, 70, 53));
    host_expect("its icon cell", same(place.cell, 13, 0, 61, 36));
    host_expect("its label", same(place.label, 4, 38, 70, 53));
    host_expect("its icon at the cell's 8,2", same(place.icon, 21, 2, 53, 34));

    icon_layout_grid(1, 452, &x, &y);
    host_expect("the Recycle Bin a grid cell down", x == 0 && y == 75);
    icon_layout_place(x, y, 57, 1, &place);
    host_expect("the Recycle Bin's bounds", same(place.bounds, 7, 75, 68, 128));
    host_expect("its label", same(place.label, 7, 113, 68, 128));
}

/* A column holds as many cells as the view's height, then the next column starts. */
static void test_columns(void)
{
    int32_t x;
    int32_t y;

    icon_layout_grid(6, 452, &x, &y);
    host_expect("the seventh item heads the second column", x == 75 && y == 0);
    icon_layout_grid(2, 40, &x, &y);
    host_expect("a view lower than a cell holds one a column", x == 150 && y == 0);
}

/*
 * A folder's rows hold as many cells as its width (SV4:113: a 312-wide client
 * holds four a row), then the next row starts; the icon's corner is the cell
 * + (8, 2), as LVM_GETITEMPOSITION answers it (SV4:29-58).
 */
static void test_rows(void)
{
    IconLayoutPlace place;
    int32_t x;
    int32_t y;

    icon_layout_rows(3, 312, &x, &y);
    host_expect("the fourth item ends the first row", x == 225 && y == 0);
    icon_layout_rows(4, 312, &x, &y);
    host_expect("the fifth heads the second", x == 0 && y == 75);
    icon_layout_place(x, y, 40, 1, &place);
    host_expect("its icon at the cell's 8,2 past the cell's 13",
                place.icon.left == 21 && place.icon.top == 77);
    icon_layout_rows(2, 40, &x, &y);
    host_expect("a view narrower than a cell holds one a row", x == 0 && y == 150);
}

/*
 * Small icons keep the large icons' places, scaled 75 → 112 across and 75 → 17
 * down (SW4:49-64); a list fills its columns down (SW4:110-124).
 */
static void test_small(void)
{
    IconLayoutPlace place;
    int32_t x;
    int32_t y;

    icon_layout_small_grid(3, 312, &x, &y);
    host_expect("small: the fourth item 3 columns of 112 over", x == 336 && y == 0);
    icon_layout_small_grid(4, 312, &x, &y);
    host_expect("small: the fifth a row of 17 down", x == 0 && y == 17);
    icon_layout_place_small(x, y, 40, &place);
    host_expect("small: the icon at the corner", same(place.icon, 0, 17, 16, 33));
    host_expect("small: LVIR_ICON 16 by the row", same(place.cell, 0, 17, 16, 34));
    host_expect("small: the label from 16, its text + 4", same(place.label, 16, 17, 60, 34));
    icon_layout_list_grid(16, 271, 152, &x, &y);
    host_expect("list: 15 rows in 271, the 17th second in column 2", x == 152 && y == 17);
}

/* Two lines make the label 28 pixels high. */
static void test_lines(void)
{
    IconLayoutPlace place;

    icon_layout_place(0, 0, 50, 2, &place);
    host_expect_u32("two lines", (uint32_t) (place.label.bottom - place.label.top), 28U);
}

void test_icon_layout(void)
{
    test_desktop();
    test_columns();
    test_rows();
    test_small();
    test_lines();
}
