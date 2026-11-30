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
    icon_layout_list_grid(6, 134, 112, &x, &y);
    host_expect("list: 6 rows in 134, the scroll bar's room kept, the 7th in column 2",
                x == 112 && y == 0);
}

/*
 * Line up Icons on the desktop (R11 §8, SHOTSD5): My Computer 141,97 to
 * 171,77; the Bin 266,202 to 246,227; A 433,40 to 396,77; B 434,264 to
 * 471,227; C 536,312 and D 551,307 both round to (7,4), D keeps it and C goes
 * a column left to 471,302.
 */
static void test_line_up(void)
{
    static const IconLayoutPoint corners[6] = {{141, 97},  {266, 202}, {433, 40},
                                               {434, 264}, {536, 312}, {551, 307}};
    static const IconLayoutPoint lined[6] = {{171, 77},  {246, 227}, {396, 77},
                                             {471, 227}, {471, 302}, {546, 302}};
    IconLayoutPoint out[6];
    bool all = true;

    icon_layout_snap(corners, 6, true, out);
    for (int index = 0; index < 6; index++) {
        all = all && out[index].x == lined[index].x && out[index].y == lined[index].y;
    }
    host_expect("the desktop's six icons lined up as Windows 95 lined them", all);

    static const IconLayoutPoint twins[2] = {{21, 2}, {30, 10}};

    icon_layout_snap(twins, 2, false, out);
    host_expect("in a folder the later goes a column right",
                out[0].x == 21 && out[0].y == 2 && out[1].x == 96 && out[1].y == 2);

    static const IconLayoutPoint taken[2] = {{21, 2}, {171, 2}};
    int32_t x;
    int32_t y;

    icon_layout_first_free(taken, 2, false, 312, &x, &y);
    host_expect("a new item takes the first free cell, rows first", x == 75 && y == 0);
}

/* A stand-in font: every character 6 pixels wide. */
static int32_t six_wide(const char *text, uint32_t length, void *context)
{
    (void) text;
    (void) context;
    return (int32_t) length * 6;
}

/*
 * Labels wrap word by word at 71 pixels (R11 §8: W71 one line, W72 two), onto
 * as many lines as it takes; a word wider than a line stays whole on its own.
 */
static void test_wrap(void)
{
    IconLayoutLine lines[ICON_LAYOUT_LINES];
    int32_t widest = 0;

    host_expect_u32("the limit is 71", ICON_LAYOUT_TEXT_MAX, 71);
    host_expect_u32("11 characters, 66 pixels: one line",
                    icon_layout_wrap("Hello World", six_wide, 0, lines, ICON_LAYOUT_LINES, &widest),
                    1);
    host_expect_u32("its width", (uint32_t) widest, 66);
    host_expect_u32(
        "four words of 5: two a line, two lines",
        icon_layout_wrap("aaaaa bbbbb ccccc ddddd", six_wide, 0, lines, ICON_LAYOUT_LINES, &widest),
        2);
    host_expect("the second line starts at the third word",
                lines[1].start == 12 && lines[1].length == 11);
    host_expect_u32("eight words: four lines",
                    icon_layout_wrap("aaaaa bbbbb ccccc ddddd eeeee fffff ggggg hhhhh", six_wide, 0,
                                     lines, ICON_LAYOUT_LINES, &widest),
                    4);
    host_expect_u32("a word of 20 stays whole on its own line",
                    icon_layout_wrap("ab abcdefghijklmnopqrst cd", six_wide, 0, lines,
                                     ICON_LAYOUT_LINES, &widest),
                    3);
    host_expect("the long word alone", lines[1].start == 3 && lines[1].length == 20);
    host_expect_u32("its width held to the limit", (uint32_t) widest, 71);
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
    test_line_up();
    test_wrap();
    test_lines();
}
