/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_MAPPING_H_
#define _GUI_MAPPING_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * How a DC maps the points a program gives (Q119MAP, ADR-811). On each axis a
 * logical coordinate, less the window's origin, times the viewport's extent
 * over the window's, plus the viewport's origin, is a device coordinate.
 *
 * Where the two extents are equal, as in MM_TEXT, what is drawn only moves and
 * keeps its 32 bits (PROVISIONAL); LPtoDP and DPtoLP keep 16. Where they
 * differ the arithmetic is Windows 95's, in 16 bits and with its rounding, so
 * that a picture has the pixels it has there.
 */

/* SetMapMode's modes. */
#define GUI_MM_TEXT 1U
#define GUI_MM_LOMETRIC 2U
#define GUI_MM_HIMETRIC 3U
#define GUI_MM_LOENGLISH 4U
#define GUI_MM_HIENGLISH 5U
#define GUI_MM_TWIPS 6U
#define GUI_MM_ISOTROPIC 7U
#define GUI_MM_ANISOTROPIC 8U

/* One direction of a mapping. Neither extent is ever 0. */
typedef struct GuiAxis
{
    int32_t window_origin;
    int32_t window_extent;
    int32_t viewport_origin;
    int32_t viewport_extent;
} GuiAxis;

typedef struct GuiMapping
{
    uint32_t mode;
    GuiAxis x;
    GuiAxis y;
} GuiMapping;

/* A pair of extents, as a program sets and reads them. */
typedef struct GuiExtents
{
    int32_t x;
    int32_t y;
} GuiExtents;

/**
 * @brief MM_TEXT with its origins at 0, where every DC starts
 */
void gui_mapping_init(GuiMapping *mapping);

/**
 * @brief SetMapMode: a mode and the extents it brings; the origins stay
 *
 * @return False for a number no mode has, which changes nothing
 */
bool gui_mapping_set_mode(GuiMapping *mapping, uint32_t mode);

/**
 * @brief SetWindowExtEx, which only MM_ISOTROPIC and MM_ANISOTROPIC follow
 *
 * @return The extents before; 0 by 0 where one asked for is 0, which changes nothing
 */
GuiExtents gui_mapping_set_window_extents(GuiMapping *mapping, GuiExtents extents);

/**
 * @brief SetViewportExtEx, which only MM_ISOTROPIC and MM_ANISOTROPIC follow
 *
 * @param[out] old_out The extents before, left as it is on failure
 * @return False where one asked for is 0, which changes nothing
 */
bool gui_mapping_set_viewport_extents(GuiMapping *mapping, GuiExtents extents, GuiExtents *old_out);

/**
 * @brief An extent times @p times over @p over, as the Scale calls make their new one
 */
int32_t gui_mapping_scaled_extent(int32_t extent, int32_t times, int32_t over);

/**
 * @brief A coordinate through an axis of two different extents, @p times over @p over
 *
 * What gui_axis_to_device and gui_axis_to_logical come to there.
 */
int32_t gui_axis_scale(int32_t value, int32_t from, int32_t times, int32_t over, int32_t to);

/**
 * @brief Whether the axis only moves what goes through it
 */
static inline bool gui_axis_moves(const GuiAxis *axis)
{
    return axis->window_extent == axis->viewport_extent;
}

/**
 * @brief A logical coordinate as a device one
 */
static inline int32_t gui_axis_to_device(const GuiAxis *axis, int32_t value)
{
    return gui_axis_moves(axis) ? value - axis->window_origin + axis->viewport_origin
                                : gui_axis_scale(value, axis->window_origin, axis->viewport_extent,
                                                 axis->window_extent, axis->viewport_origin);
}

/**
 * @brief A device coordinate as a logical one
 */
static inline int32_t gui_axis_to_logical(const GuiAxis *axis, int32_t value)
{
    return gui_axis_moves(axis) ? value - axis->viewport_origin + axis->window_origin
                                : gui_axis_scale(value, axis->viewport_origin, axis->window_extent,
                                                 axis->viewport_extent, axis->window_origin);
}

/**
 * @brief The device units a logical extent takes from @p from on, negative where they run the other
 * way
 *
 * Its two ends go through the mapping, so the same extent may take one more
 * or one less elsewhere (Q119MDR bitblt).
 */
static inline int32_t gui_axis_device_extent(const GuiAxis *axis, int32_t from, int32_t extent)
{
    return gui_axis_moves(axis)
               ? extent
               : gui_axis_to_device(axis, (int32_t) ((uint32_t) from + (uint32_t) extent)) -
                     gui_axis_to_device(axis, from);
}

/**
 * @brief Whether device coordinates fall along the axis while logical ones rise
 */
static inline bool gui_axis_turned(const GuiAxis *axis)
{
    return (axis->window_extent < 0) != (axis->viewport_extent < 0);
}

/**
 * @brief A logical distance as a device one, wherever it starts; it changes its sign on an axis
 * that runs the other way
 */
static inline int32_t gui_axis_device_distance(const GuiAxis *axis, int32_t distance)
{
    return gui_axis_moves(axis)
               ? distance
               : gui_axis_scale(distance, 0, axis->viewport_extent, axis->window_extent, 0);
}

/**
 * @brief A logical length as a device one, with its own sign whichever way the axis runs: how wide
 * a pen is, how high a font (Q119MTX)
 */
static inline int32_t gui_axis_device_length(const GuiAxis *axis, int32_t length)
{
    int32_t distance = gui_axis_device_distance(axis, length);

    return gui_axis_turned(axis) ? -distance : distance;
}

/**
 * @brief A number of pixels in logical units as TEXTMETRIC and the character widths have it, never
 * below 0
 *
 * It is what lies between the device's first point and one so far from it,
 * each put through the mapping by itself: 11 pixels where 15 are 10 units come
 * to 8 with the viewport's origin at 1 and to 7 with it at 30 (Q119MTX tm).
 */
int32_t gui_axis_logical_measure(const GuiAxis *axis, int32_t pixels);

/**
 * @brief A number of pixels in logical units as the text extents have it, never below 0
 *
 * The origins play no part here (Q119MTX te).
 */
int32_t gui_axis_logical_extent(const GuiAxis *axis, int32_t pixels);

/**
 * @brief LPtoDP's answer, in 16 bits whatever the extents
 */
int32_t gui_axis_lp_to_dp(const GuiAxis *axis, int32_t value);

/**
 * @brief DPtoLP's answer, in 16 bits whatever the extents
 */
int32_t gui_axis_dp_to_lp(const GuiAxis *axis, int32_t value);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_MAPPING_H_ */
