/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DC's path: which points go on from the last figure and which begin one,
 * what a full block refuses, and the polygons the figures make. And the
 * outlines pens of 1 and of 5 pixels make of figures, held to the regions
 * Windows 95 made of them, read from the trace itself.
 */

#include "host_test.h"

#include <stdio.h>
#include <string.h>

#include "gui_path.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q119PTH.TXT"

#define ROOM 6U
#define BYTES (sizeof(GuiPath) + ROOM * sizeof(GuiPathPoint))

/* Blocks as words, for their alignment. */
static uint32_t small_block[BYTES / sizeof(uint32_t)];
static uint32_t large_block[2U * BYTES / sizeof(uint32_t)];

static GfxPoint points[16];
static uint32_t counts[16];

static void test_path_figures(void)
{
    static const GfxPoint line[2] = {{10, 20}, {30, 40}};
    static const GfxPoint next[2] = {{30, 40}, {50, 60}};
    GuiPath *path = (GuiPath *) small_block;

    gui_path_init(path, BYTES);
    host_expect_u32("the block's room is counted", path->room, ROOM);
    host_expect("a path begins open", path->open && !path->goes_on);
    host_expect_u32("an empty path makes no polygon", gui_path_polygons(path, points, counts, 16),
                    0);

    host_expect("a line is added", gui_path_add(path, line, 2, 10, 20, GuiPathJoined));
    host_expect("and one that goes on", gui_path_add(path, next, 2, 10, 20, GuiPathJoined));
    host_expect_u32("which shares its first point", path->count, 3);
    host_expect_u32("both are one polygon", gui_path_polygons(path, points, counts, 16), 1);
    host_expect_u32("of three points", counts[0], 3);
    host_expect("less the origin",
                points[0].x == 0 && points[0].y == 0 && points[2].x == 40 && points[2].y == 40);

    path->goes_on = false;
    host_expect("a line after a move", gui_path_add(path, next, 2, 0, 0, GuiPathJoined));
    host_expect_u32("begins a figure", gui_path_polygons(path, points, counts, 16), 2);
    host_expect("with both its points", counts[0] == 3 && counts[1] == 2 && points[3].x == 30);
    host_expect("which goes on, too", path->goes_on && !path->points[3].closed);
}

static void test_path_room(void)
{
    static const GfxPoint triangle[3] = {{1, 2}, {3, 4}, {5, 6}};
    GuiPath *path = (GuiPath *) small_block;
    GuiPath *larger = (GuiPath *) large_block;

    gui_path_init(path, BYTES);
    host_expect("a polygon", gui_path_add(path, triangle, 3, 0, 0, GuiPathClosed));
    host_expect("is closed, and nothing goes on from it",
                path->points[0].closed && !path->points[1].closed && !path->goes_on);
    host_expect("a polyline fills the block", gui_path_add(path, triangle, 3, 0, 0, GuiPathOpen));
    host_expect("and is not closed", path->points[3].starts && !path->points[3].closed);
    host_expect("nor does anything go on from it", !path->goes_on);
    host_expect("a full block takes no more", !gui_path_add(path, triangle, 1, 0, 0, GuiPathOpen));
    host_expect_u32("and stays as it was", path->count, 6);
    host_expect_u32("too many points for the caller", gui_path_polygons(path, points, counts, 5),
                    0);

    path->goes_on = true;
    host_expect("the point it goes on from takes no room",
                gui_path_add(path, triangle, 1, 0, 0, GuiPathJoined) && path->count == 6);

    gui_path_move(larger, 2U * BYTES, path);
    host_expect("a larger block has the same path",
                larger->count == 6 && larger->open && larger->goes_on && larger->points[5].x == 5);
    host_expect("its own size, and more room", larger->bytes == 2U * BYTES && larger->room > ROOM);
    host_expect("and takes more", gui_path_add(larger, triangle, 3, 0, 0, GuiPathClosed));
    host_expect_u32("three polygons", gui_path_polygons(larger, points, counts, 16), 3);
}

#define SIDE 64
#define WIDE_ROOM 512U

static uint8_t filled[SIDE][SIDE];

static void put_run(void *context, int32_t y, int32_t left, int32_t right)
{
    (void) context;
    for (int32_t x = left; x <= right; x++) {
        filled[y][x] = 1;
    }
}

/*
 * The pixels unlike Windows 95's in the region it made of a figure widened,
 * the @p nth of that name in the trace: "rgn|f=NAME|k=3|..." and lines of its
 * rectangles, "rects|i=0|r=3,2,5,3|...". The trace has the first 48 of them,
 * so what lies from the last one's row down is not looked at when it is full.
 */
static uint32_t unlike_trace(const char *name, uint32_t nth)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char head[64];
    char line[256];
    uint32_t seen = 0;
    uint32_t rects = 0;
    uint32_t wrong = 0;
    int32_t end = SIDE;
    bool inside = false;

    if (file == NULL) {
        return UINT32_MAX;
    }
    snprintf(head, sizeof(head), "Q119PTH|rgn|f=%s|", name);
    while (fgets(line, sizeof(line), file) != NULL) {
        bool listed = strncmp(line, "Q119PTH|rects|", 14) == 0;

        if (inside && !listed) {
            break;
        }
        inside = inside || (strncmp(line, head, strlen(head)) == 0 && ++seen == nth);
        for (char *at = inside && listed ? strstr(line, "|r=") : NULL; at != NULL;
             at = strstr(at + 3, "|r=")) {
            int left;
            int top;
            int right;
            int bottom;

            if (sscanf(at, "|r=%d,%d,%d,%d", &left, &top, &right, &bottom) != 4) {
                break;
            }
            rects++;
            end = rects == 48U ? top : SIDE;
            for (int32_t y = top; y < bottom; y++) {
                for (int32_t x = left; x < right; x++) {
                    filled[y][x] ^= 1U;
                }
            }
        }
    }
    fclose(file);
    for (int32_t y = 0; y < end; y++) {
        for (int32_t x = 0; x < SIDE; x++) {
            wrong += filled[y][x];
        }
    }

    return rects != 0 ? wrong : UINT32_MAX;
}

static void test_path_widen(void)
{
    static const GfxPoint triangle[4] = {{4, 4}, {34, 9}, {12, 33}, {12, 33}};
    static const GfxPoint level[2] = {{6, 20}, {30, 20}};
    /* Which of the trace's regions of that name: those of the path come first, and of width 0. */
    static const struct
    {
        const char *name;
        const GfxPoint *points;
        uint32_t count;
        gui_path_join_t join;
        uint32_t width;
        uint32_t nth;
    } cases[] = {
        /* "open" is also the name of a path not ended yet, which made no region. */
        {"open", triangle, 3, GuiPathJoined, 1, 4}, {"polygon", triangle, 3, GuiPathClosed, 1, 3},
        {"poly", triangle, 4, GuiPathOpen, 1, 3},   {"line", level, 2, GuiPathJoined, 1, 3},
        {"open", triangle, 3, GuiPathJoined, 5, 5}, {"polygon", triangle, 4, GuiPathClosed, 5, 4},
        {"poly", triangle, 3, GuiPathOpen, 5, 4},   {"line", level, 2, GuiPathJoined, 5, 4},
    };
    static uint32_t wide_block[(sizeof(GuiPath) + WIDE_ROOM * sizeof(GuiPathPoint)) / 4U];
    static GfxPoint outline[WIDE_ROOM];
    static uint32_t outline_counts[WIDE_ROOM];
    GuiPath *path = (GuiPath *) large_block;
    GuiPath *wide = (GuiPath *) wide_block;

    for (size_t index = 0; index < sizeof(cases) / sizeof(cases[0]); index++) {
        char what[96];

        gui_path_init(path, sizeof(large_block));
        gui_path_init(wide, sizeof(wide_block));
        gui_path_add(path, cases[index].points, cases[index].count, 0, 0, cases[index].join);
        snprintf(what, sizeof(what), "%s, %u wide", cases[index].name,
                 (unsigned) cases[index].width);
        host_expect(what, gui_path_widen(path, cases[index].width, wide));

        uint32_t polygons = gui_path_polygons(wide, outline, outline_counts, WIDE_ROOM);

        memset(filled, 0, sizeof(filled));
        gfx_polygons_runs(outline, outline_counts, polygons, false, put_run, NULL);
        snprintf(what, sizeof(what), "%s, %u wide: pixels unlike Windows 95's", cases[index].name,
                 (unsigned) cases[index].width);
        host_expect_u32(what, unlike_trace(cases[index].name, cases[index].nth), 0);
    }

    /* Room for some of the outline is not enough, and a figure of one point has none. */
    gui_path_init(path, sizeof(large_block));
    gui_path_init((GuiPath *) small_block, BYTES);
    gui_path_add(path, triangle, 3, 0, 0, GuiPathOpen);
    host_expect("a block too small says so", !gui_path_widen(path, 5, (GuiPath *) small_block));
    gui_path_init(path, sizeof(large_block));
    gui_path_init(wide, sizeof(wide_block));
    gui_path_add(path, triangle + 2, 2, 0, 0, GuiPathClosed);
    host_expect("a point has no outline", gui_path_widen(path, 5, wide) && wide->count == 0);

    /* Tried again in a larger block, points that repeat are left out as they were the first time.
     */
    static const GfxPoint repeats[] = {{10, 10}, {10, 10}, {30, 12}, {30, 12}, {20, 30}, {20, 30}};

    for (uint32_t closed = 0; closed < 2U; closed++) {
        gui_path_init(path, sizeof(large_block));
        gui_path_add(path, repeats, 6, 0, 0, closed != 0 ? GuiPathClosed : GuiPathOpen);
        gui_path_init(wide, sizeof(wide_block));
        (void) gui_path_widen(path, 5, wide);

        uint32_t once = wide->count;

        gui_path_init(wide, sizeof(wide_block));
        host_expect("a second try is as good as the first",
                    gui_path_widen(path, 5, wide) && once != 0 && wide->count == once);
    }
}

void test_gui_path(void)
{
    test_path_widen();
    test_path_figures();
    test_path_room();
}
