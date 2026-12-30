/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DC's path: which points go on from the last figure and which begin one,
 * what a full block refuses, and the polygons the figures make.
 */

#include "host_test.h"

#include "gui_path.h"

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

void test_gui_path(void)
{
    test_path_figures();
    test_path_room();
}
