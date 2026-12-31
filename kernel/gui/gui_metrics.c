/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_metrics.h"

#include "gui_frame.h"
#include "gui_screen.h"

/*
 * Q06METR's 80 answers, six to a row as the probe printed them. The frame,
 * caption and track sizes are the ones gui_frame.h lays windows out by; the
 * screen's own, 0 here, are screen_metric's.
 */
/* clang-format off */
static const int32_t metrics[GUI_METRICS] = {
    0, 0, 16, 16, GUI_FRAME_CAPTION, GUI_FRAME_BORDER,
    GUI_FRAME_BORDER, GUI_FRAME_DIALOG, GUI_FRAME_DIALOG, 16, 16, 32,
    32, 32, 32, 19, 0, 0,
    0, 1, 16, 16, 0, 0,
    0, 0, 0, 0, GUI_MINMAX_MIN_TRACK_WIDTH, GUI_MINMAX_MIN_TRACK_HEIGHT,
    GUI_CAPTION_ZONE, GUI_CAPTION_ZONE, GUI_FRAME_THICK, GUI_FRAME_THICK,
        GUI_MINMAX_MIN_TRACK_WIDTH, GUI_MINMAX_MIN_TRACK_HEIGHT,
    4, 4, 75, 75, 0, 0,
    0, 2, 0, 2, 2, 160,
    24, 16, 16, 16, 13, 15,
    18, 18, 0, 160, 24, 0,
    0, 0, 0, 3, 0, 0,
    0, 0, 2, 2, 0, 13,
    13, 0, 0, 0, 0, 0,
    0, 0,
};
/* clang-format on */

/*
 * The metrics that follow the screen: its size, the room a full-screen window
 * gets below a caption, the largest tracking size and a maximized window's,
 * each held at 640x480 by Q06METR and at 800x600 by V1's Q105SWCH.
 */
static bool screen_metric(uint32_t index, int32_t *value)
{
    int32_t width = gui_screen_width();
    int32_t height = gui_screen_height();

    switch (index) {
    case 0:  /* SM_CXSCREEN */
    case 16: /* SM_CXFULLSCREEN */
        *value = width;
        return true;
    case 1: /* SM_CYSCREEN */
        *value = height;
        return true;
    case 17: /* SM_CYFULLSCREEN */
        *value = height - GUI_FRAME_CAPTION;
        return true;
    case 59: /* SM_CXMAXTRACK */
        *value = width + GUI_MINMAX_MAX_TRACK_MORE;
        return true;
    case 60: /* SM_CYMAXTRACK */
        *value = height + GUI_MINMAX_MAX_TRACK_MORE;
        return true;
    case 61: /* SM_CXMAXIMIZED */
        *value = width + 2 * GUI_FRAME_THICK;
        return true;
    case 62: /* SM_CYMAXIMIZED */
        *value = height + 2 * GUI_FRAME_THICK;
        return true;
    default:
        return false;
    }
}

int32_t gui_metric(uint32_t index)
{
    int32_t value;

    if (screen_metric(index, &value)) {
        return value;
    }

    return index < GUI_METRICS ? metrics[index] : 0;
}

RECT gui_metrics_adjust(uint32_t style, uint32_t ex_style, RECT client)
{
    /*
     * Any window large enough that no inset is cut short, and with the raised
     * edge only where a window of these styles has it.
     */
    RECT probe = {0, 0, 1024, 1024};
    RECT inner = gui_frame_client_ex(style, gui_frame_ex_style(style, ex_style), probe);
    RECT window = {
        client.left - (inner.left - probe.left),
        client.top - (inner.top - probe.top),
        client.right + (probe.right - inner.right),
        client.bottom + (probe.bottom - inner.bottom),
    };

    return window;
}
