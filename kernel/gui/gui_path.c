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

/* A direction, with a length of DIRECTION_ONE. */
typedef struct
{
    int32_t x;
    int32_t y;
} Direction;

#define DIRECTION_ONE 4096
/* Half a pen's width along a direction: the direction by the width, by twice DIRECTION_ONE. */
#define HALF_WIDTH_SHIFT 13
#define WIDTH_MAX 0x7FFFU

/* What is added before the shift: a half to round, and what Windows 95's pixels ask for besides. */
#define FLANK_ROUND 6144
#define CORNER_ROUND_X 2048
#define CORNER_ROUND_Y 4096

/*
 * Where a round corner has points: sixteen directions, 22.5 degrees apart from
 * 11.25 on, 0.85 of a direction long, as a corner reaches less far than a flank.
 */
#define CORNERS 16U

static const Direction corners[CORNERS] = {
    {3415, 679},   {2895, 1934},  {1934, 2895},  {679, 3415},    {-679, 3415},   {-1934, 2895},
    {-2895, 1934}, {-3415, 679},  {-3415, -679}, {-2895, -1934}, {-1934, -2895}, {-679, -3415},
    {679, -3415},  {1934, -2895}, {2895, -1934}, {3415, -679},
};

/* The outline being made: the path that takes it, and whether it still had room. */
typedef struct
{
    GuiPath *path;
    uint32_t width;
    bool starts;
    bool held;
} Outline;

/* A figure's points, from its first or, @p backwards, from its last. */
typedef struct
{
    const GuiPathPoint *points;
    uint32_t count;
    uint32_t sides;
    bool backwards;
} Walk;

static void put_point(Outline *outline, int32_t x, int32_t y)
{
    GuiPath *path = outline->path;

    if (path->count == path->room) {
        outline->held = false;
        return;
    }
    path->points[path->count++] = (GuiPathPoint) {
        .x = (int16_t) x, .y = (int16_t) y, .starts = outline->starts, .closed = outline->starts};
    outline->starts = false;
}

static void put_flank(Outline *outline, GuiPathPoint at, Direction out)
{
    int32_t width = (int32_t) outline->width;

    put_point(outline, at.x + ((out.x * width + FLANK_ROUND) >> HALF_WIDTH_SHIFT),
              at.y + ((out.y * width + FLANK_ROUND) >> HALF_WIDTH_SHIFT));
}

static uint32_t square_root(uint64_t value)
{
    uint32_t root = 0;

    for (uint32_t bit = 1U << 20; bit != 0; bit >>= 1U) {
        uint32_t tried = root | bit;

        if ((uint64_t) tried * tried <= value) {
            root = tried;
        }
    }

    return root;
}

/* The direction away from a side, to its left on the screen as it is walked along. */
static Direction away_from(GuiPathPoint from, GuiPathPoint to)
{
    int32_t across = to.x - from.x;
    int32_t down = to.y - from.y;
    uint32_t columns = (uint32_t) (across < 0 ? -across : across);
    uint32_t rows = (uint32_t) (down < 0 ? -down : down);
    /* In sixteenths of a pixel. */
    uint32_t length = square_root(((uint64_t) columns * columns + (uint64_t) rows * rows) << 8U);
    int32_t x = (int32_t) ((rows << 16U) / length);
    int32_t y = (int32_t) ((columns << 16U) / length);

    return (Direction) {down < 0 ? -x : x, across < 0 ? y : -y};
}

/* Above 0 when @p to is clockwise of @p from on the screen, by less than half a turn. */
static int32_t turn(Direction from, Direction to)
{
    return from.x * to.y - from.y * to.x;
}

/* The round corner's points between two directions, clockwise. */
static void put_corner(Outline *outline, GuiPathPoint at, Direction from, Direction to)
{
    int32_t width = (int32_t) outline->width;
    uint32_t first = 0;

    while (first < CORNERS && !(turn(from, corners[first]) > 0 &&
                                turn(from, corners[(first + CORNERS - 1U) % CORNERS]) <= 0)) {
        first++;
    }
    for (uint32_t index = 0; index < CORNERS / 2U; index++) {
        Direction corner = corners[(first + index) % CORNERS];

        if (turn(corner, to) <= 0 || turn(from, corner) <= 0) {
            break;
        }
        put_point(outline, at.x + ((corner.x * width + CORNER_ROUND_X) >> HALF_WIDTH_SHIFT),
                  at.y + ((corner.y * width + CORNER_ROUND_Y) >> HALF_WIDTH_SHIFT));
    }
}

/* The @p index-th point of a walk, going round. */
static GuiPathPoint walked(const Walk *walk, uint32_t index)
{
    uint32_t at = index % walk->count;

    /* A closed figure is walked back from its first point, an open one from its last. */
    if (walk->backwards) {
        at = walk->sides == walk->count ? (walk->count - at) % walk->count : walk->count - 1U - at;
    }

    return walk->points[at];
}

/*
 * One flank of a figure, from end to end or all the way round: outside a bend
 * by a round corner, inside one through the figure's own point.
 */
static void put_along(Outline *outline, const Walk *walk)
{
    bool closed = walk->sides == walk->count;

    for (uint32_t side = 0; side < walk->sides; side++) {
        GuiPathPoint from = walked(walk, side);
        GuiPathPoint to = walked(walk, side + 1U);
        Direction out = away_from(from, to);

        put_flank(outline, from, out);
        put_flank(outline, to, out);
        if (side + 1U < walk->sides || closed) {
            Direction next = away_from(to, walked(walk, side + 2U));

            if (turn(out, next) > 0) {
                put_corner(outline, to, out, next);
            } else {
                put_point(outline, to.x, to.y);
            }
        }
    }
    if (!closed) {
        GuiPathPoint end = walked(walk, walk->sides);
        Direction out = away_from(walked(walk, walk->sides - 1U), end);
        Direction ahead = {-out.y, out.x};
        Direction back = {-out.x, -out.y};

        put_corner(outline, end, out, ahead);
        put_corner(outline, end, ahead, back);
    }
}

static void put_strips(Outline *outline, const Walk *walk)
{
    for (uint32_t side = 0; side < walk->sides; side++) {
        GuiPathPoint from = walked(walk, side);
        GuiPathPoint to = walked(walk, side + 1U);
        int32_t across = to.x - from.x;
        int32_t down = to.y - from.y;
        bool shallow = (across < 0 ? -across : across) > (down < 0 ? -down : down);
        int32_t right = shallow ? 0 : 1;
        int32_t below = shallow ? 1 : 0;

        outline->starts = true;
        put_point(outline, from.x, from.y);
        put_point(outline, to.x, to.y);
        put_point(outline, to.x + right, to.y + below);
        put_point(outline, from.x + right, from.y + below);
    }
}

/* A figure's points without those that repeat the one before, and how many are left. */
static uint32_t drop_repeats(GuiPathPoint *points, uint32_t count)
{
    uint32_t kept = 1;

    for (uint32_t index = 1; index < count; index++) {
        if (points[index].x != points[kept - 1U].x || points[index].y != points[kept - 1U].y) {
            points[kept++] = points[index];
        }
    }
    while (points[0].closed && kept > 1U && points[kept - 1U].x == points[0].x &&
           points[kept - 1U].y == points[0].y) {
        kept--;
    }
    /* The rest repeat the last, so that a second try, in a larger block, drops them again. */
    for (uint32_t index = kept; index < count; index++) {
        points[index].x = points[kept - 1U].x;
        points[index].y = points[kept - 1U].y;
    }

    return kept;
}

/* A figure of one point alone has no side, and no outline (PROVISIONAL). */
static void widen_figure(Outline *outline, GuiPathPoint *points, uint32_t count)
{
    bool closed = points[0].closed;
    uint32_t left = drop_repeats(points, count);
    Walk walk = {points, left, closed ? left : left - 1U, false};

    if (left < 2U) {
        return;
    }
    if (outline->width <= 1U) {
        put_strips(outline, &walk);
        return;
    }
    outline->starts = true;
    put_along(outline, &walk);
    walk.backwards = true;
    outline->starts = closed;
    put_along(outline, &walk);
}

bool gui_path_widen(GuiPath *path, uint32_t width, GuiPath *wide)
{
    Outline outline = {wide, width < WIDTH_MAX ? width : WIDTH_MAX, true, true};
    uint32_t first = 0;

    while (first < path->count && outline.held) {
        uint32_t next = first + 1U;

        while (next < path->count && !path->points[next].starts) {
            next++;
        }
        widen_figure(&outline, &path->points[first], next - first);
        first = next;
    }

    return outline.held;
}
