/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The arrangements held to what Windows 95 did with Q80SHL's windows: a1 and
 * a2 sizable, am maximized, an minimized, af with no sizing border, ah hidden;
 * a2 disabled where the flags skip it; k1 to k4 a parent's children.
 */

#include "host_test.h"

#include <stdio.h>

#include "gui_arrange.h"

static bool same(RECT a, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return a.left == left && a.top == top && a.right == right && a.bottom == bottom;
}

static void start(GuiArrangeSlot *slots, bool a2_skipped)
{
    slots[0] = (GuiArrangeSlot) {GuiArrangeSized, {20, 40, 180, 140}};
    slots[1] = (GuiArrangeSlot) {a2_skipped ? GuiArrangeLeft : GuiArrangeSized, {60, 80, 220, 180}};
    slots[2] = (GuiArrangeSlot) {GuiArrangeRestored, {100, 120, 260, 220}};
    slots[3] = (GuiArrangeSlot) {GuiArrangeLeft, {160, 456, 320, 480}};
    slots[4] = (GuiArrangeSlot) {GuiArrangeMoved, {180, 200, 340, 300}};
    slots[5] = (GuiArrangeSlot) {GuiArrangeLeft, {220, 240, 380, 340}};
}

static void test_cascade(void)
{
    GuiArrangeSlot slots[6];
    RECT screen = {0, 0, 640, 456};
    RECT rect = {80, 60, 560, 400};

    start(slots, false);
    host_expect_u32("cas places four", gui_arrange_cascade(screen, slots, 6), 4);
    host_expect("cas: the last first, 22 pixels a step, 508x324 (Q80SHL 80:191-196)",
                same(slots[4].rect, 0, 0, 160, 100) && same(slots[1].rect, 44, 44, 552, 368) &&
                    same(slots[0].rect, 66, 66, 574, 390) &&
                    same(slots[2].rect, 100, 120, 260, 220));

    start(slots, false);
    host_expect_u32("casr places four", gui_arrange_cascade(rect, slots, 6), 4);
    host_expect("casr: 370x230 in the rect (80:199-204)",
                same(slots[4].rect, 80, 60, 240, 160) && same(slots[1].rect, 124, 104, 494, 334) &&
                    same(slots[0].rect, 146, 126, 516, 356));

    start(slots, true);
    host_expect_u32("cassk places three", gui_arrange_cascade(rect, slots, 6), 3);
    host_expect("cassk: the disabled one left out (80:207-212)",
                same(slots[4].rect, 80, 60, 240, 160) && same(slots[0].rect, 124, 104, 494, 334) &&
                    same(slots[1].rect, 60, 80, 220, 180));

    GuiArrangeSlot kids[4] = {
        {GuiArrangeSized, {10, 10, 130, 90}},
        {GuiArrangeSized, {40, 40, 160, 120}},
        {GuiArrangeLeft, {0, 269, 160, 293}},
        {GuiArrangeLeft, {100, 100, 220, 180}},
    };

    host_expect_u32("pcas places two", gui_arrange_cascade((RECT) {0, 0, 412, 269}, kids, 4), 2);
    host_expect("pcas: 324x181 in the client less one row (80:291-296)",
                same(kids[1].rect, 0, 0, 324, 181) && same(kids[0].rect, 22, 22, 346, 203));
}

static void test_tile(void)
{
    GuiArrangeSlot slots[6];
    RECT screen = {0, 0, 640, 456};
    RECT rect = {80, 60, 560, 400};

    for (uint32_t way = 0; way < 2; way++) {
        char what[96];

        start(slots, false);
        snprintf(what, sizeof(what), "a 2x2 grid of 320x228 either way (%u)", way);
        host_expect_u32(what, gui_arrange_tile(screen, way == 1, slots, 6), 4);
        host_expect(what, same(slots[0].rect, 0, 0, 320, 228) &&
                              same(slots[1].rect, 0, 228, 320, 456) &&
                              same(slots[4].rect, 320, 228, 480, 328));

        start(slots, false);
        gui_arrange_tile(rect, way == 1, slots, 6);
        host_expect("240x170 in the rect (80:224-246)",
                    same(slots[0].rect, 80, 60, 320, 230) &&
                        same(slots[1].rect, 80, 230, 320, 400) &&
                        same(slots[4].rect, 320, 230, 480, 330));
    }

    start(slots, true);
    host_expect_u32("tivsk places three", gui_arrange_tile(rect, false, slots, 6), 3);
    host_expect("tivsk: three columns of 160 (80:248-252)",
                same(slots[0].rect, 80, 60, 240, 400) && same(slots[4].rect, 400, 60, 560, 160));

    GuiArrangeSlot kids[4] = {
        {GuiArrangeSized, {10, 10, 130, 90}},
        {GuiArrangeSized, {40, 40, 160, 120}},
        {GuiArrangeLeft, {0, 269, 160, 293}},
        {GuiArrangeLeft, {100, 100, 220, 180}},
    };

    host_expect_u32("ptiv places two", gui_arrange_tile((RECT) {0, 0, 412, 269}, false, kids, 4),
                    2);
    host_expect("ptiv: side by side (80:285-290)",
                same(kids[0].rect, 0, 0, 206, 269) && same(kids[1].rect, 206, 0, 412, 269));
}

static void test_layout(void)
{
    GuiArrangeEntry screen[4] = {
        {.rect = {20, 40, 180, 140}},
        {.rect = {60, 80, 220, 180}},
        {.rect = {100, 120, 260, 220}},
        {.rect = {180, 200, 340, 300}},
    };

    gui_arrange_layout(screen, 4, (RECT) {0, 0, 640, 480});
    host_expect("aw0: rows across the screen (80:256-258)",
                same(screen[0].rect, 0, 0, 640, 80) && same(screen[1].rect, 0, 80, 640, 120) &&
                    same(screen[2].rect, 0, 120, 640, 210));

    GuiArrangeEntry in_rect[4] = {
        {.rect = {20, 40, 180, 140}},
        {.rect = {60, 80, 220, 180}},
        {.rect = {100, 120, 260, 220}},
        {.rect = {180, 200, 340, 300}},
    };

    /* a1's 20-pixel row grows to the 27 of the minimum tracking size where it is placed. */
    gui_arrange_layout(in_rect, 4, (RECT) {80, 60, 560, 400});
    host_expect("aw0r: rows in the rect (80:264-266)",
                same(in_rect[0].rect, 80, 60, 560, 80) && same(in_rect[1].rect, 80, 80, 560, 120) &&
                    same(in_rect[2].rect, 80, 120, 560, 210));

    /*
     * A parent's children: their places on the screen against the parent's
     * client, Windows 95's own mix (its client 104 pixels in: 80:298-299).
     */
    GuiArrangeEntry kids[2] = {
        {.rect = {114, 133, 234, 213}},
        {.rect = {144, 163, 264, 243}},
    };

    gui_arrange_layout(kids, 2, (RECT) {0, 0, 412, 293});
    host_expect("paw: side by side, 189 and 223 wide",
                same(kids[0].rect, 0, 0, 189, 293) && same(kids[1].rect, 189, 0, 412, 293));

    /* Windows as CW_USEDEFAULT places them, the last one first in the list (PROVISIONAL). */
    GuiArrangeEntry stairs[3] = {
        {.rect = {44, 44, 524, 383}},
        {.rect = {22, 22, 502, 361}},
        {.rect = {0, 0, 480, 339}},
    };

    gui_arrange_layout(stairs, 3, (RECT) {0, 0, 640, 452});
    host_expect("a cascade: one below, two beside each other above it",
                same(stairs[0].rect, 0, 361, 640, 452) && same(stairs[1].rect, 251, 0, 640, 361) &&
                    same(stairs[2].rect, 0, 0, 251, 180));

    GuiArrangeEntry pair[2] = {
        {.rect = {86, 19, 415, 337}},
        {.rect = {36, 329, 297, 449}},
    };

    gui_arrange_layout(pair, 2, (RECT) {0, 0, 640, 452});
    host_expect("two that barely overlap part where they do, one above the other",
                same(pair[0].rect, 0, 0, 640, 333) && same(pair[1].rect, 0, 333, 640, 452));

    GuiArrangeEntry touching[2] = {
        {.rect = {0, 0, 1, 1}},
        {.rect = {1, 1, 2, 2}},
    };

    gui_arrange_layout(touching, 2, (RECT) {0, 0, 2, 2});
    host_expect("two that touch at a corner grow down before they grow across",
                same(touching[0].rect, 0, 0, 1, 2) && same(touching[1].rect, 1, 0, 2, 2));

    GuiArrangeEntry flat[3] = {
        {.rect = {66, 66, 666, 206}},
        {.rect = {44, 44, 383, 473}},
        {.rect = {22, 22, 622, 451}},
    };

    gui_arrange_layout(flat, 3, (RECT) {0, 0, 800, 572});
    host_expect("a third with no room between two ends without a height",
                same(flat[0].rect, 0, 0, 800, 206) && same(flat[1].rect, 0, 206, 800, 572) &&
                    same(flat[2].rect, 0, 206, 800, 206));

    GuiArrangeEntry holder[2] = {
        {.rect = {0, 0, 300, 300}},
        {.rect = {50, 50, 100, 100}},
    };

    gui_arrange_layout(holder, 2, (RECT) {0, 0, 640, 480});
    host_expect("a window holding another whole stays out of its way",
                holder[0].covers && !holder[1].covers);
}

static bool at(POINT place, int32_t x, int32_t y)
{
    return place.x == x && place.y == y;
}

/* An MDI client 592 by 354 and its icons, as Q41MDIB has them, and Windows 95's own rule. */
static void test_icons(void)
{
    const RECT client = {0, 0, 592, 354};
    const POINT corner = {0, 330};
    const POINT beside = {160, 330};
    const POINT low = {400, 319};
    const POINT high = {0, 318};

    host_expect("icons of a row go from the left",
                gui_arrange_icon_first(corner, beside, 354) &&
                    !gui_arrange_icon_first(beside, corner, 354));
    host_expect("an icon is of the row it is nearest to, the lowest first",
                gui_arrange_icon_first(low, high, 354) && !gui_arrange_icon_first(high, low, 354));
    host_expect("neither of two alike is first", !gui_arrange_icon_first(corner, corner, 354));

    host_expect("arrange: 0,330, then 160,330 and 320,330",
                at(gui_arrange_icon_place(client, 0), 0, 330) &&
                    at(gui_arrange_icon_place(client, 1), 160, 330) &&
                    at(gui_arrange_icon_place(client, 2), 320, 330));
    host_expect("the fourth starts the row above", at(gui_arrange_icon_place(client, 3), 0, 306));
    host_expect("an area's own corner is where they start",
                at(gui_arrange_icon_place((RECT) {10, 0, 330, 456}, 1), 170, 432) &&
                    at(gui_arrange_icon_place((RECT) {10, 0, 330, 456}, 2), 10, 408));
    host_expect("an area too narrow for one has one in each row",
                at(gui_arrange_icon_place((RECT) {0, 0, 100, 100}, 1), 0, 52));
}

void test_gui_arrange(void)
{
    test_cascade();
    test_tile();
    test_layout();
    test_icons();
}
