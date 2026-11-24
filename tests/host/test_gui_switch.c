/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_switch.h"

static bool same_rect(RECT a, RECT b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

/* SW01 and SW02: five windows, the box at 145,186 on a 640x480 screen with no taskbar. */
static void test_measured(void)
{
    RECT box = gui_switch_box(640, (RECT) {0, 0, 640, 480});

    host_expect("the box where Q84SWCH found it", same_rect(box, (RECT) {145, 186, 495, 293}));
    host_expect("SW01's highlight round the second cell",
                same_rect(gui_switch_cell(box, 5, 1), (RECT) {257, 205, 300, 248}));
    host_expect("SW02's round the third",
                same_rect(gui_switch_cell(box, 5, 2), (RECT) {300, 205, 343, 248}));
    host_expect("the first cell, its icon's opaque part from 221",
                same_rect(gui_switch_cell(box, 5, 0), (RECT) {214, 205, 257, 248}));
    host_expect("the sunken field, 159,258 to 480,282",
                same_rect(gui_switch_field(box), (RECT) {159, 258, 481, 283}));
}

/* Under a taskbar the box is centred on the work area's height (SHOTSA4: 145,172). */
static void test_work_area(void)
{
    RECT box = gui_switch_box(640, (RECT) {0, 0, 640, 452});

    host_expect("SHOTSA4's box", same_rect(box, (RECT) {145, 172, 495, 279}));
}

/* A row holds seven cells; more windows than that are not shown (PROVISIONAL). */
static void test_row(void)
{
    RECT box = gui_switch_box(640, (RECT) {0, 0, 640, 480});
    RECT first = gui_switch_cell(box, 9, 0);
    RECT seventh = gui_switch_cell(box, 9, 6);

    host_expect_u32("seven cells span the row", (uint32_t) (seventh.right - first.left), 7U * 43U);
    host_expect("one window's cell is centred",
                same_rect(gui_switch_cell(box, 1, 0), (RECT) {300, 205, 343, 248}));
}

void test_gui_switch(void)
{
    test_measured();
    test_work_area();
    test_row();
}
