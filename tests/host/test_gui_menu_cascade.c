/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_menu_cascade.h"
#include "host_test.h"

static const RECT screen = {0, 0, 640, 480};

static void expect_rect(const char *what, RECT rect, int32_t left, int32_t top, int32_t right,
                        int32_t bottom)
{
    host_expect(what, rect.left == left && rect.top == top && rect.right == right &&
                          rect.bottom == bottom);
}

static RECT rect_of(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    RECT rect = {left, top, right, bottom};

    return rect;
}

/* Q82MENU kbar: File's level at 24,61; Open's, from its second item (81 on the screen), right. */
static void test_right(void)
{
    bool leftward = false;
    RECT level = gui_menu_cascade_place(rect_of(24, 61, 98, 135), rect_of(27, 81, 95, 98), 85, 108,
                                        screen, &leftward);

    expect_rect("kbar.3: right of the parent, 6 in, 3 above the item", level, 92, 78, 177, 186);
    host_expect("still to the right", !leftward);
}

/* Q82MENU kedge: near the right edge each level goes left, and the next follows. */
static void test_left(void)
{
    bool leftward = false;
    RECT open = gui_menu_cascade_place(rect_of(504, 329, 578, 403), rect_of(504, 349, 572, 366), 85,
                                       108, screen, &leftward);

    expect_rect("kedge.2: left, its right 3 inside the parent's left", open, 422, 346, 507, 454);
    host_expect("now to the left", leftward);

    RECT more =
        gui_menu_cascade_place(open, rect_of(425, 366, 504, 383), 84, 91, screen, &leftward);

    expect_rect("kedge.3: left again", more, 341, 363, 425, 454);

    /* A level under one that went left goes left where the right would fit (82:560). */
    leftward = true;
    expect_rect("inherited",
                gui_menu_cascade_place(rect_of(100, 100, 180, 200), rect_of(103, 103, 177, 120), 50,
                                       40, screen, &leftward),
                53, 100, 103, 140);
}

/* Q82MENU tpm_edge: a level that runs off the bottom lines its last item up with its item. */
static void test_up(void)
{
    bool leftward = false;
    RECT t2 = gui_menu_cascade_place(rect_of(520, 390, 594, 464), rect_of(523, 410, 591, 427), 85,
                                     108, screen, &leftward);

    expect_rect("tpm_edge.2: left and up", t2, 438, 322, 523, 430);

    RECT t3 = gui_menu_cascade_place(t2, rect_of(441, 410, 520, 427), 84, 91, screen, &leftward);

    expect_rect("tpm_edge.3: left and up again", t3, 357, 339, 441, 430);
}

/* A bar's item: under it, above it when that does not fit, at the top when neither does. */
static void test_drop(void)
{
    expect_rect("kbar.1: under File",
                gui_menu_cascade_drop(rect_of(24, 43, 52, 61), 74, 74, screen), 24, 61, 98, 135);
    expect_rect("kedge.1: above the item",
                gui_menu_cascade_drop(rect_of(504, 403, 545, 421), 74, 74, screen), 504, 329, 578,
                403);
    expect_rect("long: at the top, running off the screen",
                gui_menu_cascade_drop(rect_of(82, 43, 119, 61), 84, 686, screen), 82, 0, 166, 686);
}

/* Q82MENU's TrackPopupMenuEx cases, a 74 by 74 popup. */
static void test_track(void)
{
    RECT vex = {250, 460, 350, 480};
    RECT hex = {560, 180, 640, 220};
    RECT vbot = {250, 100, 350, 120};

    expect_rect("tc_vnone: kept on the screen",
                gui_menu_cascade_track(rect_of(300, 470, 374, 544), NULL, true, screen), 300, 406,
                374, 480);
    expect_rect("tc_vex: above the excluded rectangle",
                gui_menu_cascade_track(rect_of(300, 470, 374, 544), &vex, true, screen), 300, 386,
                374, 460);
    expect_rect("tc_hex: left of it, its top kept",
                gui_menu_cascade_track(rect_of(600, 200, 674, 274), &hex, false, screen), 486, 200,
                560, 274);
    expect_rect("tc_vbot: where it fits, the rectangle does nothing",
                gui_menu_cascade_track(rect_of(300, 26, 374, 100), &vbot, true, screen), 300, 26,
                374, 100);
}

void test_gui_menu_cascade(void)
{
    test_track();
    test_right();
    test_left();
    test_up();
    test_drop();
}
