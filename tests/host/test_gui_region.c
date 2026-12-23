/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_region.h"

/* Twice as many slits as a region holds itself: always more pieces than that. */
#define FIELD (4 * (int32_t) GUI_REGION_OWN)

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

static uint32_t area_of(const GuiRegion *region)
{
    uint32_t area = 0;

    for (uint32_t index = 0; index < region->count; index++) {
        RECT rect = region->rects[index];

        area += (uint32_t) ((rect.right - rect.left) * (rect.bottom - rect.top));
    }

    return area;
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
 * than a region holds itself, and there is no room to be had. Whatever was
 * dropped, no pixel the region still claims may lie under a window above or
 * outside the window itself.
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
    host_expect("and stayed within its capacity", region.count <= GUI_REGION_OWN);
    host_expect("its pieces never overlap", !rects_overlap(&region));
    host_expect("and it never widened", !widened);
    host_expect("but still holds something", kept > 0);
}

/* Room as the kernel gives it: what a region had stays good while it copies its pieces over. */
#define ROOM_RECTS 4096U
#define ROOMS 4U

static RECT rooms[ROOMS][ROOM_RECTS];
static uint32_t rooms_given;

static RECT *room_for(const GuiRegion *region, uint32_t rects)
{
    RECT *room = rooms[rooms_given % ROOMS];

    (void) region;
    if (rects > ROOM_RECTS) {
        return NULL;
    }
    rooms_given++;
    for (uint32_t index = 0; index < ROOM_RECTS; index++) {
        room[index] = (RECT) {-1, -1, FIELD + 1, FIELD + 1};
    }

    return room;
}

/* Whether a region holds, of a rectangle, what is in none of the slits, and nothing else. */
static bool between(const GuiRegion *region, RECT inside, const RECT *slits, uint32_t count)
{
    static bool held[FIELD][FIELD];

    memset(held, 0, sizeof(held));
    for (uint32_t index = 0; index < region->count; index++) {
        RECT rect = region->rects[index];

        if (!gui_rect_equal(gui_rect_intersect(rect, inside), rect)) {
            return false;
        }
        for (int32_t y = rect.top; y < rect.bottom; y++) {
            for (int32_t x = rect.left; x < rect.right; x++) {
                if (held[y][x]) {
                    return false;
                }
                held[y][x] = true;
            }
        }
    }
    for (int32_t y = inside.top; y < inside.bottom; y++) {
        for (int32_t x = inside.left; x < inside.right; x++) {
            bool slit = false;

            for (uint32_t index = 0; index < count && !slit; index++) {
                slit = x >= slits[index].left && x < slits[index].right && y >= slits[index].top &&
                       y < slits[index].bottom;
            }
            if (held[y][x] == slit) {
                return false;
            }
        }
    }

    return true;
}

/*
 * The same field with room to be had: a region grows as often as its pieces
 * need, whole each time, and so do one made from it and one added to; and it
 * is handed out in parts that need no room of their own.
 */
static void test_room(void)
{
    RECT whole = {0, 0, FIELD, FIELD};
    RECT corner = {3, 5, FIELD - 40, FIELD - 9};
    RECT slits[FIELD / 2];
    GuiRegion region;
    GuiRegion part;
    uint32_t from = 0;
    uint32_t parts = 0;
    uint32_t area = 0;

    gui_region_set_room(room_for);
    rooms_given = 0;
    gui_region_init(&region, whole);
    for (uint32_t index = 0; index < FIELD / 2; index++) {
        int32_t x = (int32_t) index * 2;

        slits[index] = (RECT) {x, 1 + (int32_t) (index % 3), x + 1, FIELD - (int32_t) (index % 5)};
        gui_region_subtract(&region, slits[index]);
    }
    host_expect("with room nothing is dropped",
                region.dropped == 0 && region.count > 2U * GUI_REGION_OWN);
    host_expect("having grown more than once", rooms_given > 1);
    host_expect("the field between the slits, each pixel once",
                between(&region, whole, slits, FIELD / 2));

    while (from < region.count) {
        from = gui_region_cut(&part, &region, from, corner);
        host_expect("a part needs no room",
                    part.given == NULL && part.dropped == 0 && part.count <= GUI_REGION_OWN);
        area += area_of(&part);
        parts++;
    }
    host_expect("in as few parts as hold it",
                parts == (region.count + GUI_REGION_OWN - 1U) / GUI_REGION_OWN);

    gui_region_inside(&part, &region, corner);
    host_expect("what lies inside a rectangle", between(&part, corner, slits, FIELD / 2));
    host_expect("the parts are all of it", area == area_of(&part));

    gui_region_add(&region, (RECT) {0, 0, FIELD, 10});
    gui_region_subtract(&region, (RECT) {0, 0, FIELD, 8});
    host_expect("added to and cut again",
                region.dropped == 0 && gui_region_contains(&region, 0, 8) &&
                    gui_region_contains(&region, 2, 9) && !gui_region_contains(&region, 2, 10) &&
                    !gui_region_contains(&region, 1, 7) && !rects_overlap(&region));

    gui_region_init(&region, whole);
    host_expect("made anew, it is one piece in itself",
                region.count == 1 && region.given == NULL && region.rects == region.own);

    gui_region_set_room(NULL);
}

/*
 * Our Save As box as Paint shows it, on the screen: its face round its ten
 * visible controls, cut in the order they sit in, takes more pieces than a
 * region holds until they are joined. Every pixel of the face stays, the
 * gaps beside the file name and to the right of the list and the buttons
 * among them, and no control's.
 */
static void test_box_face(void)
{
    static const RECT controls[] = {
        {14, 100, 76, 113},   {78, 95, 285, 117},  {9, 123, 417, 261},  {11, 272, 65, 285},
        {84, 269, 317, 289},  {11, 298, 80, 311},  {84, 295, 317, 316}, {336, 269, 411, 292},
        {336, 298, 411, 321}, {285, 93, 408, 121},
    };
    RECT client = {3, 90, 423, 329};
    GuiRegion region;
    bool whole = true;

    gui_region_init(&region, client);
    for (uint32_t index = 0; index < sizeof(controls) / sizeof(controls[0]); index++) {
        gui_region_subtract(&region, controls[index]);
    }
    for (int32_t y = client.top; y < client.bottom; y++) {
        for (int32_t x = client.left; x < client.right; x++) {
            bool under = false;

            for (uint32_t index = 0; index < sizeof(controls) / sizeof(controls[0]); index++) {
                RECT control = controls[index];

                under = under || (x >= control.left && x < control.right && y >= control.top &&
                                  y < control.bottom);
            }
            whole = whole && gui_region_contains(&region, x, y) == !under;
        }
    }

    host_expect("the face round the controls, nothing dropped", region.dropped == 0);
    host_expect("every pixel of the face and none of a control's", whole);
    host_expect("the gap beside the file name", gui_region_contains(&region, 320, 275));
    host_expect("its pieces never overlap", !rects_overlap(&region));
}

/*
 * A dialog's face round a grid of five by five controls, as a page of check
 * boxes lays them out: its 36 pieces once cut and joined are more than 32,
 * and the face must still be whole, every gap between the controls kept.
 */
static void test_grid_face(void)
{
    RECT client = {0, 0, 230, 160};
    GuiRegion region;
    bool whole = true;

    gui_region_init(&region, client);
    for (int32_t row = 0; row < 5; row++) {
        for (int32_t column = 0; column < 5; column++) {
            RECT control = {10 + column * 44, 10 + row * 30, 44 + column * 44, 30 + row * 30};

            gui_region_subtract(&region, control);
        }
    }
    for (int32_t y = client.top; y < client.bottom; y++) {
        for (int32_t x = client.left; x < client.right; x++) {
            int32_t column = (x - 10) / 44;
            int32_t row = (y - 10) / 30;
            bool under = x >= 10 && y >= 10 && column < 5 && row < 5 && (x - 10) % 44 < 34 &&
                         (y - 10) % 30 < 20;

            whole = whole && gui_region_contains(&region, x, y) == !under;
        }
    }

    host_expect("the face round the grid, nothing dropped", region.dropped == 0);
    host_expect("every gap between the controls", whole);
    host_expect("its pieces never overlap", !rects_overlap(&region));
}

static bool same(RECT rect, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return rect.left == left && rect.top == top && rect.right == right && rect.bottom == bottom;
}

/* Q29BASE's SubtractRect cases, on a = 10,10,50,40. */
static void test_rect_subtract(void)
{
    RECT a = {10, 10, 50, 40};

    host_expect("a strip off the right",
                same(gui_rect_subtract(a, (RECT) {30, 0, 60, 50}), 10, 10, 30, 40));
    host_expect("a strip off the left",
                same(gui_rect_subtract(a, (RECT) {0, 0, 30, 50}), 30, 10, 50, 40));
    host_expect("a strip off the bottom",
                same(gui_rect_subtract(a, (RECT) {0, 30, 60, 50}), 10, 10, 50, 30));
    host_expect("a strip off the top",
                same(gui_rect_subtract(a, (RECT) {0, 0, 60, 20}), 10, 20, 50, 40));
    host_expect("a hole leaves it whole",
                same(gui_rect_subtract(a, (RECT) {20, 15, 30, 25}), 10, 10, 50, 40));
    host_expect("a corner leaves it whole",
                same(gui_rect_subtract(a, (RECT) {30, 0, 60, 20}), 10, 10, 50, 40));
    host_expect("apart, it stays",
                same(gui_rect_subtract(a, (RECT) {60, 60, 70, 70}), 10, 10, 50, 40));
    host_expect("covered, nothing is left",
                gui_rect_is_empty(gui_rect_subtract(a, (RECT) {0, 0, 60, 60})));
    host_expect("an empty one takes nothing",
                same(gui_rect_subtract(a, (RECT) {20, 20, 20, 30}), 10, 10, 50, 40));
    host_expect("nothing from nothing",
                same(gui_rect_subtract((RECT) {50, 40, 10, 10}, a), 0, 0, 0, 0));
}

/* A strip and the update a scroll carried below it, as Q30DRAW's scr_pending leaves them. */
static void test_around(void)
{
    RECT backwards = gui_rect_around((RECT) {30, 40, 10, 20}, 3);
    RECT empty = gui_rect_around((RECT) {5, 5, 5, 5}, 6);
    RECT far = gui_rect_around((RECT) {INT32_MIN + 1, 0, INT32_MAX - 1, 7}, 2);

    host_expect("sides put in order", same(backwards, 7, 17, 33, 43));
    host_expect("room around an empty one", same(empty, -1, -1, 11, 11));
    host_expect("sides stop at the edge of the plane", same(far, INT32_MIN, -2, INT32_MAX, 9));
}

static void test_add(void)
{
    GuiRegion region;

    gui_region_init(&region, (RECT) {0, 0, 292, 30});
    gui_region_add(&region, (RECT) {0, 30, 50, 50});
    host_expect("two pieces, both kept", area_of(&region) == 292 * 30 + 50 * 20 &&
                                             same(gui_region_bounds(&region), 0, 0, 292, 50));
    gui_region_add(&region, (RECT) {0, 20, 100, 40});
    host_expect("an overlap counted once", area_of(&region) == 292 * 30 + 50 * 20 + 50 * 10);
    gui_region_add(&region, (RECT) {5, 5, 5, 9});
    host_expect("an empty one adds nothing", area_of(&region) == 292 * 30 + 50 * 20 + 50 * 10);
    host_expect("each pixel once",
                gui_region_contains(&region, 60, 35) && !gui_region_contains(&region, 60, 45));
}

/* A shape with a hole, a row in two parts, rows with nothing in them, and a last wide one. */
static const RECT shape[] = {{2, 0, 12, 3},    {2, 3, 4, 8},    {9, 3, 12, 8},  {2, 8, 12, 9},
                             {0, 9, 5, 14},    {8, 9, 17, 14},  {0, 17, 1, 18}, {6, 17, 7, 18},
                             {16, 17, 17, 18}, {-3, 18, 20, 22}};
#define SHAPE_RECTS (sizeof(shape) / sizeof(shape[0]))

static bool in_shape(int32_t x, int32_t y)
{
    for (uint32_t index = 0; index < SHAPE_RECTS; index++) {
        RECT rect = shape[index];

        if (x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom) {
            return true;
        }
    }

    return false;
}

static bool in_rect(RECT rect, int32_t x, int32_t y)
{
    return x >= rect.left && x < rect.right && y >= rect.top && y < rect.bottom;
}

/* An L with a hole of its own, as other windows above leave one. */
static void start_region(GuiRegion *region)
{
    gui_region_init(region, (RECT) {4, 3, 34, 30});
    gui_region_subtract(region, (RECT) {24, 20, 34, 30});
    gui_region_subtract(region, (RECT) {10, 6, 13, 11});
}

/* Whether both hold of @p before what they should, the shape moved by @p dx, @p dy. */
static bool shaped_right(const GuiRegion *before, int32_t dx, int32_t dy, RECT within)
{
    GuiRegion kept;
    GuiRegion left;

    start_region(&kept);
    gui_region_intersect_shape(&kept, shape, SHAPE_RECTS, dx, dy);
    start_region(&left);
    gui_region_subtract_shape(&left, shape, SHAPE_RECTS, dx, dy, within);

    if (rects_overlap(&kept) || rects_overlap(&left) || kept.dropped + left.dropped != 0) {
        return false;
    }
    for (int32_t y = 0; y < 40; y++) {
        for (int32_t x = 0; x < 40; x++) {
            bool was = gui_region_contains(before, x, y);
            bool shaped = in_shape(x - dx, y - dy);

            if (gui_region_contains(&kept, x, y) != (was && shaped) ||
                gui_region_contains(&left, x, y) != (was && !(shaped && in_rect(within, x, y)))) {
                return false;
            }
        }
    }

    return true;
}

/* A region cut to a shape, and one with the shape taken out, wherever the shape lies. */
static void test_shape(void)
{
    static const RECT everywhere = {-100, -100, 100, 100};
    GuiRegion region;
    bool right = true;
    bool limited = true;

    start_region(&region);
    for (int32_t dy = -24; dy < 34; dy++) {
        for (int32_t dx = -21; dx < 38; dx++) {
            right = right && shaped_right(&region, dx, dy, everywhere);
        }
    }
    for (int32_t top = 0; top < 24; top++) {
        RECT within = {9, top, 23, top + 7};

        limited = limited && shaped_right(&region, 7, 4, within);
    }
    host_expect("cut to a shape, or with the shape taken out", right);
    host_expect("which counts only where it is said to", limited);

    gui_region_init(&region, (RECT) {0, 0, 40, 40});
    gui_region_subtract_shape(&region, shape, SHAPE_RECTS, 8, 8, (RECT) {5, 8, 28, 30});
    host_expect("in no more pieces than its rows need", region.count == 4 + 2 + 3 + 2 + 3 + 1 + 4);

    gui_region_init(&region, (RECT) {0, 0, 40, 40});
    gui_region_subtract_shape(&region, shape, SHAPE_RECTS, 8, 8, (RECT) {28, 8, 28, 30});
    host_expect("a shape that counts nowhere leaves it as it was",
                region.count == 1 && same(region.rects[0], 0, 0, 40, 40));
    gui_region_intersect_shape(&region, shape, 0, 0, 0);
    host_expect("an empty shape keeps nothing", gui_region_is_empty(&region));
}

void test_gui_region(void)
{
    test_rects();
    test_around();
    test_subtract();
    test_fragmented();
    test_room();
    test_box_face();
    test_grid_face();
    test_rect_subtract();
    test_add();
    test_shape();
}
