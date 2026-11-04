/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_metrics.h"

#include "gui_frame.h"

/*
 * Q06METR's 80 answers, six to a row as the probe printed them. The frame,
 * caption and track sizes are the ones gui_frame.h lays windows out by.
 */
/* clang-format off */
static const int32_t metrics[GUI_METRICS] = {
    GUI_SCREEN_WIDTH, GUI_SCREEN_HEIGHT, 16, 16, GUI_FRAME_CAPTION, GUI_FRAME_BORDER,
    GUI_FRAME_BORDER, GUI_FRAME_DIALOG, GUI_FRAME_DIALOG, 16, 16, 32,
    32, 32, 32, 19, GUI_SCREEN_WIDTH, GUI_SCREEN_HEIGHT - GUI_FRAME_CAPTION,
    0, 1, 16, 16, 0, 0,
    0, 0, 0, 0, GUI_MINMAX_MIN_TRACK_WIDTH, GUI_MINMAX_MIN_TRACK_HEIGHT,
    GUI_CAPTION_ZONE, GUI_CAPTION_ZONE, GUI_FRAME_THICK, GUI_FRAME_THICK,
        GUI_MINMAX_MIN_TRACK_WIDTH, GUI_MINMAX_MIN_TRACK_HEIGHT,
    4, 4, 75, 75, 0, 0,
    0, 2, 0, 2, 2, 160,
    24, 16, 16, 16, 13, 15,
    18, 18, 0, 160, 24, GUI_MINMAX_MAX_TRACK_WIDTH,
    GUI_MINMAX_MAX_TRACK_HEIGHT, GUI_SCREEN_WIDTH + 2 * GUI_FRAME_THICK,
        GUI_SCREEN_HEIGHT + 2 * GUI_FRAME_THICK, 3, 0, 0,
    0, 0, 2, 2, 0, 13,
    13, 0, 0, 0, 0, 0,
    0, 0,
};
/* clang-format on */

int32_t gui_metric(uint32_t index)
{
    return index < GUI_METRICS ? metrics[index] : 0;
}

RECT gui_metrics_adjust(uint32_t style, uint32_t ex_style, RECT client)
{
    /* Any window large enough that no inset is cut short. */
    RECT probe = {0, 0, 1024, 1024};
    RECT inner = gui_frame_client_ex(style, ex_style, probe);
    RECT window = {
        client.left - (inner.left - probe.left),
        client.top - (inner.top - probe.top),
        client.right + (probe.right - inner.right),
        client.bottom + (probe.bottom - inner.bottom),
    };

    return window;
}
