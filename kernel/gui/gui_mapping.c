/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_mapping.h"

/* The screen's logical inch, in pixels, both ways (Q06METR). */
#define PIXELS_AN_INCH 96

/* The units an inch has in each mode that has a unit; MM_ISOTROPIC starts with MM_LOMETRIC's. */
static const int16_t units_an_inch[] = {
    [GUI_MM_LOMETRIC] = 254,   [GUI_MM_HIMETRIC] = 2540, [GUI_MM_LOENGLISH] = 100,
    [GUI_MM_HIENGLISH] = 1000, [GUI_MM_TWIPS] = 1440,    [GUI_MM_ISOTROPIC] = 254,
};

/* What Windows 95 takes of a number: its low half, with its sign. */
static int32_t low_half(int32_t value)
{
    return (int16_t) (uint16_t) (uint32_t) value;
}

static int32_t held(int32_t value)
{
    if (value > INT16_MAX) {
        return INT16_MAX;
    }

    return value < INT16_MIN ? INT16_MIN : value;
}

static int32_t size_of(int32_t value)
{
    return value < 0 ? -value : value;
}

void gui_mapping_init(GuiMapping *mapping)
{
    mapping->mode = GUI_MM_TEXT;
    mapping->x = (GuiAxis) {0, 1, 0, 1};
    mapping->y = (GuiAxis) {0, 1, 0, 1};
}

static void set_extents(GuiMapping *mapping, GuiExtents window, GuiExtents viewport)
{
    mapping->x.window_extent = window.x;
    mapping->y.window_extent = window.y;
    mapping->x.viewport_extent = viewport.x;
    mapping->y.viewport_extent = viewport.y;
}

bool gui_mapping_set_mode(GuiMapping *mapping, uint32_t mode)
{
    if (mode < GUI_MM_TEXT || mode > GUI_MM_ANISOTROPIC) {
        return false;
    }

    if (mode == GUI_MM_TEXT) {
        set_extents(mapping, (GuiExtents) {1, 1}, (GuiExtents) {1, 1});
    } else if (mode != GUI_MM_ANISOTROPIC) {
        /* A mode with a unit counts upwards. */
        set_extents(mapping, (GuiExtents) {units_an_inch[mode], -units_an_inch[mode]},
                    (GuiExtents) {PIXELS_AN_INCH, PIXELS_AN_INCH});
    }
    /* MM_ANISOTROPIC goes on with the extents it finds. */
    mapping->mode = mode;

    return true;
}

/* @p extent made @p size long, never less than 1 (PROVISIONAL), its direction kept. */
static int32_t resized(int32_t extent, int32_t size)
{
    int32_t length = size > 0 ? size : 1;

    return extent < 0 ? -length : length;
}

/*
 * MM_ISOTROPIC's unit is as long across as down, so there the viewport loses
 * what it has too much on one axis (Q119MAP ext).
 */
static void square_units(GuiMapping *mapping)
{
    int32_t window_x = size_of(mapping->x.window_extent);
    int32_t window_y = size_of(mapping->y.window_extent);
    int32_t viewport_x = size_of(mapping->x.viewport_extent);
    int32_t viewport_y = size_of(mapping->y.viewport_extent);

    if (viewport_x * window_y > viewport_y * window_x) {
        mapping->x.viewport_extent =
            resized(mapping->x.viewport_extent, viewport_y * window_x / window_y);
    } else {
        mapping->y.viewport_extent =
            resized(mapping->y.viewport_extent, viewport_x * window_y / window_x);
    }
}

/* The extents as Windows 95 reads them, or false where one is 0: 65536 is (Q119MAP). */
static bool read_extents(GuiExtents *extents)
{
    extents->x = low_half(extents->x);
    extents->y = low_half(extents->y);

    return extents->x != 0 && extents->y != 0;
}

static void follow(GuiMapping *mapping, GuiExtents window, GuiExtents viewport)
{
    if (mapping->mode != GUI_MM_ISOTROPIC && mapping->mode != GUI_MM_ANISOTROPIC) {
        return;
    }
    set_extents(mapping, window, viewport);
    if (mapping->mode == GUI_MM_ISOTROPIC) {
        square_units(mapping);
    }
}

GuiExtents gui_mapping_set_window_extents(GuiMapping *mapping, GuiExtents extents)
{
    GuiExtents old = {mapping->x.window_extent, mapping->y.window_extent};
    GuiExtents viewport = {mapping->x.viewport_extent, mapping->y.viewport_extent};

    if (!read_extents(&extents)) {
        return (GuiExtents) {0, 0};
    }
    follow(mapping, extents, viewport);

    return old;
}

/* One extent alone of 0 is refused as two are, which is what was measured (PROVISIONAL). */
bool gui_mapping_set_viewport_extents(GuiMapping *mapping, GuiExtents extents, GuiExtents *old_out)
{
    GuiExtents old = {mapping->x.viewport_extent, mapping->y.viewport_extent};
    GuiExtents window = {mapping->x.window_extent, mapping->y.window_extent};

    if (!read_extents(&extents)) {
        return false;
    }
    follow(mapping, window, extents);
    *old_out = old;

    return true;
}

int32_t gui_mapping_scaled_extent(int32_t extent, int32_t times, int32_t over)
{
    int32_t product = extent * low_half(times);

    /* Over 0 it is as long as can be (Q100GBAD scale0da). */
    if (low_half(over) == 0) {
        return product < 0 ? INT16_MIN : INT16_MAX;
    }

    return held(product / low_half(over));
}

/*
 * To the nearest, a half away from 0. The half is the divisor's shifted, so
 * that of an odd negative one is the larger: DPtoLP(0) is -1 where a viewport
 * of -1 is a window of 3 (Q119MAP third).
 */
int32_t gui_axis_scale(int32_t value, int32_t from, int32_t times, int32_t over, int32_t to)
{
    int32_t product = (low_half(value) - low_half(from)) * times;
    int32_t half = over >> 1;

    if ((product < 0) != (over < 0)) {
        half = -half;
    }

    return held((product + half) / over + low_half(to));
}

/* Between equal extents the two origins are one step of 16 bits (Q119MAP far). */
static int32_t step_of(const GuiAxis *axis)
{
    return low_half(low_half(axis->viewport_origin) - low_half(axis->window_origin));
}

int32_t gui_axis_lp_to_dp(const GuiAxis *axis, int32_t value)
{
    return gui_axis_moves(axis) ? held(low_half(value) + step_of(axis))
                                : gui_axis_to_device(axis, value);
}

int32_t gui_axis_dp_to_lp(const GuiAxis *axis, int32_t value)
{
    return gui_axis_moves(axis) ? held(low_half(value) - step_of(axis))
                                : gui_axis_to_logical(axis, value);
}

int32_t gui_axis_logical_measure(const GuiAxis *axis, int32_t pixels)
{
    if (gui_axis_moves(axis)) {
        return pixels;
    }

    int32_t measure = gui_axis_to_logical(axis, pixels) - gui_axis_to_logical(axis, 0);

    return measure < 0 ? -measure : measure;
}

int32_t gui_axis_logical_extent(const GuiAxis *axis, int32_t pixels)
{
    if (gui_axis_moves(axis)) {
        return pixels;
    }

    int32_t units = gui_axis_scale(pixels, 0, axis->window_extent, axis->viewport_extent, 0);

    return units < 0 ? -units : units;
}
