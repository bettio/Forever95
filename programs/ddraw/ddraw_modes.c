/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_modes.h"

/*
 * A DirectDraw mode is shown by the display server: 32 bits as the desktop
 * is, 16 bits converted while presenting. No 8-bit mode is listed, as there
 * are no palettes; which modes and in what order DirectX 3 lists them is
 * PROVISIONAL until Q106DDRW's mode list.
 */
static const uint32_t depths[] = {16, 32};

#define DEPTHS_COUNT (sizeof(depths) / sizeof(depths[0]))

static bool listed_before(const uint32_t *widths, const uint32_t *heights, uint32_t index)
{
    for (uint32_t before = 0; before < index; before++) {
        if (widths[before] == widths[index] && heights[before] == heights[index]) {
            return true;
        }
    }
    return false;
}

uint32_t ddraw_modes_list(const uint32_t *widths, const uint32_t *heights, uint32_t sizes,
                          DdrawMode *modes, uint32_t capacity)
{
    uint32_t count = 0;

    for (uint32_t index = 0; index < sizes; index++) {
        if (listed_before(widths, heights, index)) {
            continue;
        }
        for (uint32_t depth = 0; depth < DEPTHS_COUNT && count < capacity; depth++) {
            modes[count].width = widths[index];
            modes[count].height = heights[index];
            modes[count].bits = depths[depth];
            modes[count].refresh = 0;
            count++;
        }
    }
    return count;
}

bool ddraw_modes_match(const DdrawMode *mode, uint32_t flags, const DdrawMode *filter)
{
    if ((flags & DDRAW_MODE_WIDTH) != 0 && mode->width != filter->width) {
        return false;
    }
    if ((flags & DDRAW_MODE_HEIGHT) != 0 && mode->height != filter->height) {
        return false;
    }
    if ((flags & DDRAW_MODE_PIXELFORMAT) != 0 && mode->bits != filter->bits) {
        return false;
    }
    if ((flags & DDRAW_MODE_REFRESHRATE) != 0 && mode->refresh != filter->refresh) {
        return false;
    }
    return true;
}
