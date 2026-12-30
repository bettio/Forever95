/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_path.h"

#include "libk.h"

static uint32_t room_of(uint32_t bytes)
{
    return (uint32_t) ((bytes - sizeof(GuiPath)) / sizeof(GuiPathPoint));
}

void gui_path_init(GuiPath *path, uint32_t bytes)
{
    path->bytes = bytes;
    path->room = room_of(bytes);
    path->count = 0;
    path->open = true;
    path->goes_on = false;
}

void gui_path_move(GuiPath *larger, uint32_t bytes, const GuiPath *path)
{
    memcpy(larger, path, sizeof(*path) + path->count * sizeof(path->points[0]));
    larger->bytes = bytes;
    larger->room = room_of(bytes);
}

bool gui_path_add(GuiPath *path, const GfxPoint *points, uint32_t count, int32_t origin_x,
                  int32_t origin_y, gui_path_join_t join)
{
    bool joins = join == GuiPathJoined && path->goes_on;
    uint32_t first = joins ? 1U : 0U;

    if (count > path->room - path->count + first) {
        return false;
    }
    for (uint32_t index = first; index < count; index++) {
        path->points[path->count++] = (GuiPathPoint) {
            .x = (int16_t) (points[index].x - origin_x),
            .y = (int16_t) (points[index].y - origin_y),
            .starts = index == 0,
            .closed = index == 0 && join == GuiPathClosed,
        };
    }
    path->goes_on = join == GuiPathJoined;

    return true;
}

uint32_t gui_path_polygons(const GuiPath *path, GfxPoint *points_out, uint32_t *counts_out,
                           uint32_t most)
{
    uint32_t polygons = 0;

    if (path->count > most) {
        return 0;
    }
    for (uint32_t index = 0; index < path->count; index++) {
        if (path->points[index].starts) {
            counts_out[polygons++] = 0;
        }
        counts_out[polygons - 1U]++;
        points_out[index] = (GfxPoint) {path->points[index].x, path->points[index].y};
    }

    return polygons;
}
