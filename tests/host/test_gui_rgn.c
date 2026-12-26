/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Regions held to what Windows 95's GDI answered in Q36RGN, read from the
 * trace itself (w95tests/REF/OSR2/RESULTS/AUTO/Q36RGN.TXT): its region
 * phase replayed call for call, every rgn and rects line in order; the
 * update phase's three regions rebuilt from the calls that made them; and
 * the window region's 120x80 ellipse. Then what the trace cannot show:
 * pieces joined, a result that does not fit, and the rules the probe's
 * answers stand on.
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_rgn.h"
#include "shape.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q36RGN.TXT"

#define CAPACITY 128U

static char trace[65536];

/* Where the next expected line is looked for: the trace is read in order. */
static const char *cursor;

static bool load_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");

    if (file == NULL) {
        return false;
    }

    size_t size = fread(trace, 1, sizeof(trace) - 1, file);

    trace[size] = '\0';
    fclose(file);
    cursor = trace;

    return size > 0 && size < sizeof(trace) - 1;
}

static const char *next_line(const char *prefix)
{
    const char *line = strstr(cursor, prefix);

    if (line != NULL) {
        const char *end = strchr(line, '\n');

        cursor = end != NULL ? end + 1 : line + strlen(line);
    }

    return line;
}

static bool field(const char *line, const char *key, long *value_out)
{
    const char *end = strchr(line, '\n');
    const char *at = strstr(line, key);

    if (at == NULL || (end != NULL && at > end)) {
        return false;
    }
    *value_out = strtol(at + strlen(key), NULL, 10);

    return true;
}

static bool rect_field(const char *line, const char *key, RECT *rect_out)
{
    const char *end = strchr(line, '\n');
    const char *at = strstr(line, key);
    long left;
    long top;
    long right;
    long bottom;

    if (at == NULL || (end != NULL && at > end) ||
        sscanf(at + strlen(key), "%ld,%ld,%ld,%ld", &left, &top, &right, &bottom) != 4) {
        return false;
    }
    rect_out->left = (int32_t) left;
    rect_out->top = (int32_t) top;
    rect_out->right = (int32_t) right;
    rect_out->bottom = (int32_t) bottom;

    return true;
}

static bool same_rect(RECT a, RECT b)
{
    return a.left == b.left && a.top == b.top && a.right == b.right && a.bottom == b.bottom;
}

/*
 * The next rgn line named @p name and its rects lines: GetRgnBox's type and
 * box, GetRegionData's size (a 32-byte header and 16 bytes a rectangle) and
 * every rectangle, in order.
 */
static void expect_region(const char *name, const GuiRgn *rgn)
{
    char prefix[64];
    char message[128];
    long type = -1;
    long size = -1;
    long count = -1;
    RECT box;

    snprintf(prefix, sizeof(prefix), "Q36RGN|rgn|f=%s|", name);

    const char *line = next_line(prefix);

    snprintf(message, sizeof(message), "%s: the trace has its region", name);
    host_expect(message, line != NULL);
    if (line == NULL) {
        return;
    }

    bool parsed = field(line, "|type=", &type) && rect_field(line, "|box=", &box) &&
                  field(line, "|size=", &size) && field(line, "|n=", &count);

    snprintf(message, sizeof(message), "%s: type %ld as Windows 95's", name, type);
    host_expect(message, parsed && (long) gui_rgn_type(rgn) == type);
    snprintf(message, sizeof(message), "%s: box as Windows 95's", name);
    host_expect(message, parsed && same_rect(rgn->box, box));
    snprintf(message, sizeof(message), "%s: %ld rectangles, %ld bytes", name, count, size);
    host_expect(message, parsed && (long) rgn->count == count && 32L + 16L * count == size);

    bool same = parsed && (long) rgn->count == count;

    for (uint32_t at = 0; same && at < rgn->count; at += 4) {
        char rects_prefix[64];

        snprintf(rects_prefix, sizeof(rects_prefix), "Q36RGN|rects|f=%s|at=%u|", name,
                 (unsigned) at);

        const char *rects = next_line(rects_prefix);

        for (uint32_t column = 0; same && column < 4 && at + column < rgn->count; column++) {
            char key[8];
            RECT rect;

            snprintf(key, sizeof(key), "|r%u=", (unsigned) column);
            same = rects != NULL && rect_field(rects, key, &rect) &&
                   same_rect(rect, rgn->rects[at + column]);
        }
    }
    snprintf(message, sizeof(message), "%s: every rectangle as Windows 95's, in order", name);
    host_expect(message, same);
}

static void expect_answer(const char *name, uint32_t answer)
{
    char prefix[64];
    char message[96];
    long expected = -1;

    snprintf(prefix, sizeof(prefix), "Q36RGN|combine|f=%s|", name);

    const char *line = next_line(prefix);

    snprintf(message, sizeof(message), "%s: CombineRgn answers as Windows 95 did", name);
    host_expect(message,
                line != NULL && field(line, "|r=", &expected) && (long) answer == expected);
}

static RECT rect_of(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    RECT rect = {left, top, right, bottom};

    return rect;
}

static void make_rect(GuiRgn *rgn, RECT *storage, RECT rect)
{
    gui_rgn_init(rgn, storage, CAPACITY);
    host_expect("a rectangle region fits", gui_rgn_set_rect(rgn, rect));
}

static RECT storage_a[CAPACITY];
static RECT storage_b[CAPACITY];
static RECT storage_out[CAPACITY];
static RECT storage_more[CAPACITY];

static void test_creation(void)
{
    GuiRgn rgn;

    make_rect(&rgn, storage_a, rect_of(0, 0, 10, 10));
    expect_region("rect", &rgn);
    make_rect(&rgn, storage_a, rect_of(10, 10, 0, 0));
    expect_region("inverted", &rgn);
    make_rect(&rgn, storage_a, rect_of(0, 0, 0, 0));
    expect_region("empty", &rgn);
    make_rect(&rgn, storage_a, rect_of(5, 5, 5, 20));
    expect_region("thin", &rgn);
    make_rect(&rgn, storage_a, rect_of(3, 4, 13, 9));
    expect_region("indirect", &rgn);

    gui_rgn_init(&rgn, storage_a, CAPACITY);
    host_expect("the 9x7 ellipse fits", gui_rgn_set_ellipse(&rgn, rect_of(0, 0, 9, 7)));
    expect_region("ellipse", &rgn);
}

static void test_combinations(void)
{
    static const struct
    {
        const char *name;
        RECT a;
        RECT b;
    } layouts[] = {
        {"ov", {0, 0, 10, 10}, {5, 5, 15, 15}},
        {"dj", {0, 0, 10, 10}, {20, 0, 30, 10}},
        {"in", {0, 0, 10, 10}, {2, 2, 4, 4}},
        {"eq", {0, 0, 10, 10}, {0, 0, 10, 10}},
    };
    static const char *const modes[] = {"", "and", "or", "xor", "diff", "copy"};

    for (size_t layout = 0; layout < sizeof(layouts) / sizeof(layouts[0]); layout++) {
        for (uint32_t mode = GUI_RGN_AND; mode <= GUI_RGN_COPY; mode++) {
            GuiRgn a;
            GuiRgn b;
            GuiRgn out;
            char name[16];

            make_rect(&a, storage_a, layouts[layout].a);
            make_rect(&b, storage_b, layouts[layout].b);
            gui_rgn_init(&out, storage_out, CAPACITY);
            snprintf(name, sizeof(name), "%s_%s", layouts[layout].name, modes[mode]);
            host_expect("the combination fits", gui_rgn_combine(&out, &a, &b, mode));
            expect_answer(name, gui_rgn_type(&out));
            expect_region(name, &out);
        }
    }
}

/* CombineRgn(a, a, b, RGN_OR), then the point, rectangle and equality tests on b. */
static void test_self_and_tests(void)
{
    GuiRgn a;
    GuiRgn b;
    GuiRgn out;
    GuiRgn copy;

    make_rect(&a, storage_a, rect_of(0, 0, 10, 10));
    make_rect(&b, storage_b, rect_of(5, 0, 15, 10));
    gui_rgn_init(&out, storage_out, CAPACITY);
    host_expect("a combination into a source goes through another region",
                gui_rgn_combine(&out, &a, &b, GUI_RGN_OR) && gui_rgn_copy(&a, &out));
    expect_answer("self", gui_rgn_type(&a));
    expect_region("self", &a);

    const char *line = next_line("Q36RGN|tests|");
    static const int32_t points[6][2] = {{0, 0}, {9, 9}, {10, 5}, {5, 10}, {-1, 0}, {5, 5}};
    bool same = line != NULL;

    for (uint32_t index = 0; same && index < 6; index++) {
        char key[8];
        long expected = -1;

        snprintf(key, sizeof(key), "|p%u=", (unsigned) index);
        same = field(line, key, &expected) &&
               (expected != 0) == gui_rgn_contains(&b, points[index][0], points[index][1]);
    }
    host_expect("PtInRegion's six points as Windows 95's", same);

    long inside = -1;
    long outside = -1;
    long equal = -1;
    long unequal = -1;

    host_expect("RectInRegion meets a rectangle by its last column, not past it",
                line != NULL && field(line, "|ri=", &inside) && field(line, "|ro=", &outside) &&
                    (inside != 0) == gui_rgn_overlaps(&b, rect_of(14, 2, 20, 4)) &&
                    (outside != 0) == gui_rgn_overlaps(&b, rect_of(15, 2, 20, 4)));

    make_rect(&copy, storage_more, rect_of(5, 0, 15, 10));
    host_expect("EqualRgn as Windows 95's", line != NULL && field(line, "|eq=", &equal) &&
                                                field(line, "|ne=", &unequal) &&
                                                (equal != 0) == gui_rgn_equal(&b, &copy) &&
                                                (unequal != 0) == gui_rgn_equal(&a, &copy));

    gui_rgn_offset(&copy, 3, -2);
    host_expect("set on a rectangle region", gui_rgn_set_rect(&b, rect_of(1, 2, 3, 4)));
    line = next_line("Q36RGN|move|");

    long moved = -1;

    host_expect("OffsetRgn answers the type", line != NULL && field(line, "|off=", &moved) &&
                                                  moved == (long) gui_rgn_type(&copy));
    expect_region("offset", &copy);
    expect_region("setrect", &b);
}

/*
 * The update phase: two rectangles invalidated, a band validated through
 * them, an ellipse invalidated; each region as GetUpdateRgn gave it.
 */
static void test_update_regions(void)
{
    GuiRgn update;
    GuiRgn part;
    GuiRgn out;

    gui_rgn_init(&update, storage_a, CAPACITY);
    gui_rgn_init(&out, storage_out, CAPACITY);
    make_rect(&part, storage_b, rect_of(10, 10, 40, 40));
    host_expect("the first rectangle",
                gui_rgn_combine(&out, &update, &part, GUI_RGN_OR) && gui_rgn_copy(&update, &out));
    make_rect(&part, storage_b, rect_of(60, 20, 90, 50));
    host_expect("the second rectangle",
                gui_rgn_combine(&out, &update, &part, GUI_RGN_OR) && gui_rgn_copy(&update, &out));
    next_line("Q36RGN|upd|f=two|");
    expect_region("two", &update);

    make_rect(&part, storage_b, rect_of(20, 0, 70, 30));
    host_expect("the band taken out",
                gui_rgn_combine(&out, &update, &part, GUI_RGN_DIFF) && gui_rgn_copy(&update, &out));
    next_line("Q36RGN|upd|f=valid|");
    expect_region("valid", &update);

    gui_rgn_init(&part, storage_b, CAPACITY);
    host_expect("the 30x20 ellipse fits", gui_rgn_set_ellipse(&part, rect_of(100, 60, 130, 80)));
    host_expect("the ellipse added",
                gui_rgn_combine(&out, &update, &part, GUI_RGN_OR) && gui_rgn_copy(&update, &out));
    next_line("Q36RGN|upd|f=ellipse|");
    expect_region("ellipse", &update);
}

static void test_window_region(void)
{
    GuiRgn rgn;

    gui_rgn_init(&rgn, storage_a, CAPACITY);
    host_expect("the 120x80 ellipse needs at most a rectangle a row",
                gui_rgn_ellipse_rows(rect_of(0, 0, 120, 80)) == 79U);
    host_expect("the 120x80 ellipse fits", gui_rgn_set_ellipse(&rgn, rect_of(0, 0, 120, 80)));
    next_line("Q36RGN|fn|");
    expect_region("winrgn", &rgn);
}

/* What the trace cannot show. */
static void test_rules(void)
{
    GuiRgn a;
    GuiRgn b;
    GuiRgn out;
    GuiRgn small;
    RECT one[1];

    /* A hole's four pieces, in any order, are the rectangle less the hole. */
    RECT pieces[4] = {
        {4, 2, 10, 4},
        {0, 4, 10, 10},
        {0, 0, 10, 2},
        {0, 2, 2, 4},
    };

    make_rect(&a, storage_a, rect_of(0, 0, 10, 10));
    make_rect(&b, storage_b, rect_of(2, 2, 4, 4));
    gui_rgn_init(&out, storage_out, CAPACITY);
    gui_rgn_combine(&out, &a, &b, GUI_RGN_DIFF);
    gui_rgn_init(&small, storage_more, CAPACITY);
    host_expect("pieces join into the one form",
                gui_rgn_from_pieces(&small, pieces, 4) && gui_rgn_equal(&small, &out));

    /* Pieces that touch across a band edge and side by side become one rectangle. */
    RECT halves[3] = {
        {5, 0, 10, 5},
        {0, 0, 5, 5},
        {0, 5, 10, 8},
    };

    host_expect("touching pieces are one rectangle",
                gui_rgn_from_pieces(&small, halves, 3) && small.count == 1 &&
                    same_rect(small.rects[0], rect_of(0, 0, 10, 8)));

    /* A result with no room answers false and leaves the destination empty. */
    gui_rgn_init(&small, one, 1);
    host_expect("a combination that does not fit is refused",
                !gui_rgn_combine(&small, &a, &b, GUI_RGN_DIFF) && small.count == 0 &&
                    gui_rgn_type(&small) == GUI_RGN_NULL);
    host_expect("an ellipse that does not fit is refused",
                !gui_rgn_set_ellipse(&small, rect_of(0, 0, 9, 7)) && small.count == 0);
    gui_rgn_init(&small, storage_more, 8);
    host_expect("an ellipse with room for each of its rows",
                gui_rgn_set_ellipse(&small, rect_of(0, 0, 14, 9)) && small.count <= 8 &&
                    small.box.bottom == 8);
    host_expect("  and one a row higher is refused",
                !gui_rgn_set_ellipse(&small, rect_of(0, 0, 14, 10)) && small.count == 0);
    gui_rgn_init(&small, one, 1);
    host_expect("an ellipse too wide to follow is refused",
                !gui_rgn_set_ellipse(&out, rect_of(0, 0, GFX_CORNER_MAX_EXTENT + 1, 9)) &&
                    out.count == 0 &&
                    gui_rgn_set_ellipse(&out, rect_of(0, 0, GFX_CORNER_MAX_EXTENT, 9)) &&
                    out.box.right == GFX_CORNER_MAX_EXTENT - 1);

    /* An ellipse under 3 pixels either way is the box less its last row and column. */
    host_expect("a thin ellipse is a rectangle",
                gui_rgn_set_ellipse(&small, rect_of(0, 0, 2, 9)) && small.count == 1 &&
                    same_rect(small.rects[0], rect_of(0, 0, 1, 8)));

    /* Bands with the same spans fold only when they touch. */
    make_rect(&a, storage_a, rect_of(0, 0, 10, 4));
    make_rect(&b, storage_b, rect_of(0, 6, 10, 10));
    host_expect("bands apart stay two",
                gui_rgn_combine(&out, &a, &b, GUI_RGN_OR) && out.count == 2);
    make_rect(&b, storage_b, rect_of(0, 4, 10, 10));
    host_expect("bands that touch fold into one",
                gui_rgn_combine(&out, &a, &b, GUI_RGN_OR) && out.count == 1 &&
                    same_rect(out.rects[0], rect_of(0, 0, 10, 10)));

    /* XOR of an ellipse with itself is nothing; AND with its box is itself. */
    gui_rgn_init(&a, storage_a, CAPACITY);
    gui_rgn_set_ellipse(&a, rect_of(3, 5, 40, 33));
    host_expect("an ellipse less itself is empty",
                gui_rgn_combine(&out, &a, &a, GUI_RGN_XOR) && out.count == 0);
    make_rect(&b, storage_b, rect_of(3, 5, 40, 33));
    host_expect("an ellipse within its box is itself",
                gui_rgn_combine(&out, &a, &b, GUI_RGN_AND) && gui_rgn_equal(&out, &a));
}

/*
 * A box with round corners is four ellipses, one at each corner, joined by the
 * two bars between them; an ellipse leaves its own last column and row out.
 */
static void test_round_corners(void)
{
    static const RECT corners[4] = {
        {3, 5, 24, 22},
        {60, 5, 81, 22},
        {3, 50, 24, 67},
        {60, 50, 81, 67},
    };
    const RECT box = rect_of(3, 5, 81, 67);
    GuiRgn round;
    GuiRgn joined;
    GuiRgn part;
    GuiRgn next;

    make_rect(&joined, storage_a, rect_of(3, 13, 80, 58));
    make_rect(&part, storage_b, rect_of(13, 5, 70, 66));
    gui_rgn_init(&next, storage_more, CAPACITY);
    bool made = gui_rgn_combine(&next, &joined, &part, GUI_RGN_OR);

    for (uint32_t index = 0; index < 4; index++) {
        made = made && gui_rgn_set_ellipse(&part, corners[index]) &&
               gui_rgn_combine(&joined, &next, &part, GUI_RGN_OR) &&
               gui_rgn_combine(&next, &joined, &joined, GUI_RGN_AND);
    }
    gui_rgn_init(&round, storage_out, CAPACITY);
    host_expect("round corners are four ellipses joined",
                made && gui_rgn_set_round_rect(&round, box, 20, 16) &&
                    gui_rgn_equal(&round, &next) && round.count > 4);
    host_expect("round corners given backwards",
                gui_rgn_set_round_rect(&part, rect_of(81, 67, 3, 5), 20, 16) &&
                    gui_rgn_equal(&part, &round));

    host_expect("corners larger than the box are an ellipse",
                gui_rgn_set_round_rect(&round, box, 500, 400) && gui_rgn_set_ellipse(&part, box) &&
                    gui_rgn_equal(&round, &part));
    host_expect("a round corner a pixel wide leaves the box square",
                gui_rgn_set_round_rect(&round, box, 1, 16) && round.count == 1 &&
                    same_rect(round.rects[0], rect_of(3, 5, 80, 66)));
}

/* A region is what a brush without a pen fills of the same box, at every size. */
static void test_brush_pixels(void)
{
    static uint32_t pixels[32 * 32];
    static const int32_t corners[3][2] = {{100, 100}, {5, 9}, {12, 4}};
    const GfxShapeStyle fill = {0, 0, true, GFX_RGB(0xFF, 0xFF, 0xFF), GFX_MIX_COPYPEN, NULL};
    uint32_t unlike = 0;
    GfxSurface surface;
    GuiRgn rgn;

    gfx_surface_init(&surface, pixels, 32, 32, 32 * GFX_BYTES_PER_PIXEL, gfx_format_xrgb8888());
    gui_rgn_init(&rgn, storage_a, CAPACITY);
    for (int32_t shape = 0; shape < 3 * 28 * 28; shape++) {
        const int32_t *corner = corners[shape % 3];
        int32_t right = 4 + shape / 3 % 28;
        int32_t bottom = 4 + shape / 3 / 28;
        bool same =
            gui_rgn_set_round_rect(&rgn, rect_of(2, 1, right, bottom), corner[0], corner[1]);

        memset(pixels, 0, sizeof(pixels));
        gfx_draw_round_rect(&surface, NULL, gfx_rect(2, 1, right, bottom), corner[0], corner[1],
                            &fill);
        for (int32_t at = 0; at < 32 * 32; at++) {
            bool filled =
                gfx_surface_read(&surface, (uint32_t) (at % 32), (uint32_t) (at / 32)) != 0;

            same = same && filled == gui_rgn_contains(&rgn, at % 32, at / 32);
        }
        unlike += same ? 0U : 1U;
    }
    host_expect_u32("regions unlike the brush's pixels", unlike, 0);
}

void test_gui_rgn(void)
{
    host_expect("Q36RGN's trace is readable", load_trace());
    if (trace[0] == '\0') {
        return;
    }

    test_creation();
    test_combinations();
    test_round_corners();
    test_brush_pixels();
    test_self_and_tests();
    test_update_regions();
    test_window_region();
    test_rules();
}
