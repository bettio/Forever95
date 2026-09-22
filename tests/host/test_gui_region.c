/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gui_region.h"

#define FIELD 64

static bool rects_overlap(const GuiRegion *region)
{
    for (uint32_t i = 0; i < region->count; i++) {
        for (uint32_t j = i + 1; j < region->count; j++) {
            RECT both = gui_rect_intersect(region->rects[i], region->rects[j]);

            if (!gui_rect_is_empty(both)) {
                return true;
            }
        }
    }

    return false;
}

static void test_rects(void)
{
    RECT a = {10, 10, 60, 40};
    RECT b = {40, 20, 100, 70};
    RECT both = gui_rect_intersect(a, b);
    RECT either = gui_rect_union(a, b);
    RECT apart = gui_rect_intersect(a, (RECT) {60, 40, 80, 80});
    RECT moved = gui_rect_offset(a, -44, -63);

    host_expect("intersection",
                both.left == 40 && both.top == 20 && both.right == 60 && both.bottom == 40);
    host_expect("bounding box, as Q03PAINT reported it", either.left == 10 && either.top == 10 &&
                                                             either.right == 100 &&
                                                             either.bottom == 70);
    host_expect("touching edges share no pixel", gui_rect_is_empty(apart));
    host_expect("offset",
                moved.left == -34 && moved.top == -53 && moved.right == 16 && moved.bottom == -23);
}

/* Q09EXPOS's windows: what b leaves of a, and what of a b's going uncovers. */
static void test_subtract(void)
{
    GuiRegion region;

    gui_region_init(&region, (RECT) {40, 40, 360, 280});
    gui_region_subtract(&region, (RECT) {200, 120, 520, 360});

    host_expect("an L shape", region.count == 2 && !rects_overlap(&region));
    host_expect("without the corner", !gui_region_contains(&region, 200, 120) &&
                                          !gui_region_contains(&region, 359, 279) &&
                                          gui_region_contains(&region, 199, 279) &&
                                          gui_region_contains(&region, 359, 119));

    GuiRegion uncovered;

    gui_region_init(&uncovered, (RECT) {40, 40, 360, 280});
    gui_region_intersect(&uncovered, (RECT) {200, 120, 520, 360});

    RECT client = gui_rect_intersect(gui_rect_offset(gui_region_bounds(&uncovered), -44, -63),
                                     (RECT) {0, 0, 312, 213});

    host_expect("the uncovered corner, in a's client, is Q09's rcPaint",
                client.left == 156 && client.top == 57 && client.right == 312 &&
                    client.bottom == 213);

    gui_region_subtract(&region, (RECT) {0, 0, 640, 480});
    host_expect("nothing left", gui_region_is_empty(&region));

    gui_region_init(&region, (RECT) {5, 5, 5, 20});
    host_expect("an empty rectangle is an empty region", gui_region_is_empty(&region));
}

/*
 * Scene E, on the host: a window under many narrow ones needs more pieces
 * than a region holds. Whatever was dropped, no pixel the region still
 * claims may lie under a window above or outside the window itself.
 */
static void test_fragmented(void)
{
    RECT whole = {0, 0, FIELD, FIELD};
    RECT slits[FIELD / 2];
    GuiRegion region;
    bool widened = false;
    uint32_t kept = 0;

    gui_region_init(&region, whole);
    for (uint32_t index = 0; index < FIELD / 2; index++) {
        int32_t x = (int32_t) index * 2;

        slits[index] = (RECT) {x, (int32_t) (index % 3), x + 1, FIELD - (int32_t) (index % 5)};
        gui_region_subtract(&region, slits[index]);
    }

    for (int32_t y = -1; y <= FIELD; y++) {
        for (int32_t x = -1; x <= FIELD; x++) {
            if (!gui_region_contains(&region, x, y)) {
                continue;
            }
            kept++;
            if (x < 0 || y < 0 || x >= FIELD || y >= FIELD) {
                widened = true;
            }
            for (uint32_t index = 0; index < FIELD / 2; index++) {
                RECT slit = slits[index];

                if (x >= slit.left && x < slit.right && y >= slit.top && y < slit.bottom) {
                    widened = true;
                }
            }
        }
    }

    host_expect("the region overflowed", region.dropped > 0);
    host_expect("and stayed within its capacity", region.count <= GUI_REGION_CAPACITY);
    host_expect("its pieces never overlap", !rects_overlap(&region));
    host_expect("and it never widened", !widened);
    host_expect("but still holds something", kept > 0);
}

void test_gui_region(void)
{
    test_rects();
    test_subtract();
    test_fragmented();
}
