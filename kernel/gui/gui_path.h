/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_PATH_H_
#define _GUI_PATH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "shape.h"

/*
 * A DC's path: the points of its figures, in the DC's device coordinates,
 * between BeginPath and what uses them (Q119PTH). It lies in one block of
 * memory, whose owner gives it a larger one when gui_path_add says that it is
 * full. Coordinates are 16 bits wide, as all of GDI's on Windows 95.
 */

typedef struct GuiPathPoint
{
    int16_t x;
    int16_t y;
    /* The first of its figure; and, there, whether the figure is closed. */
    bool starts;
    bool closed;
} GuiPathPoint;

typedef struct GuiPath
{
    /* The bytes the block has, this header's among them, and the points there is room for. */
    uint32_t bytes;
    uint32_t room;
    uint32_t count;
    /* Between BeginPath and EndPath. */
    bool open;
    /* The last figure goes on from its last point, until the position is moved. */
    bool goes_on;
    GuiPathPoint points[];
} GuiPath;

/* How points join a path. */
typedef enum
{
    /* On from the last figure where it goes on, whose last point is then the first here. */
    GuiPathJoined,
    /* A figure of their own, from which nothing goes on. */
    GuiPathOpen,
    /* The same, and closed. */
    GuiPathClosed
} gui_path_join_t;

/**
 * @brief An empty open path in a block of @p bytes
 */
void gui_path_init(GuiPath *path, uint32_t bytes);

/**
 * @brief A path moved to a larger block of @p bytes
 */
void gui_path_move(GuiPath *larger, uint32_t bytes, const GuiPath *path);

/**
 * @brief Add @p count points, moved left and up by an origin
 *
 * @return false, with nothing added, when there is no room for them
 */
bool gui_path_add(GuiPath *path, const GfxPoint *points, uint32_t count, int32_t origin_x,
                  int32_t origin_y, gui_path_join_t join);

/**
 * @brief The path's figures as polygons: their points one after another, and each one's count
 *
 * @param most The most points, and polygons, there is room for
 * @return How many polygons, or 0 for an empty path or one of more points
 */
uint32_t gui_path_polygons(const GuiPath *path, GfxPoint *points_out, uint32_t *counts_out,
                           uint32_t most);

/**
 * @brief The outline of what a pen @p width pixels wide draws along the path
 *
 * A pen of one pixel makes a strip of each side, a pixel high or, on a side
 * that crosses at least as many rows as columns, a pixel wide. A wider one
 * makes one figure of an open figure, down one flank and back up the other,
 * and two of a closed one, with round corners and ends (Q119PTH wide1, wide5).
 * The figures of a curve are Windows 95's but for a pixel here and there, and
 * the round corners were measured on a pen of 5 pixels alone (PROVISIONAL).
 *
 * @param path Loses the points that repeat the one before
 * @param wide An empty path, which takes the figures
 * @return false when @p wide has no room for them all
 */
bool gui_path_widen(GuiPath *path, uint32_t width, GuiPath *wide);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_PATH_H_ */
