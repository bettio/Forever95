/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_frame.h"

#define WS_DLGFRAME 0x00400000U

uint32_t gui_frame_top_level_style(uint32_t style)
{
    if ((style & (WS_POPUP | WS_CHILD)) == 0) {
        style |= WS_CAPTION;
    }

    return style;
}

uint32_t gui_frame_ex_style(uint32_t style, uint32_t ex_style)
{
    if ((style & (WS_CAPTION | WS_THICKFRAME)) != 0) {
        ex_style |= WS_EX_WINDOWEDGE;
    }

    return ex_style;
}

static int32_t frame_width(uint32_t style)
{
    if ((style & WS_THICKFRAME) != 0) {
        return GUI_FRAME_THICK;
    }
    if ((style & WS_DLGFRAME) != 0) {
        return GUI_FRAME_DIALOG;
    }
    if ((style & WS_BORDER) != 0) {
        return GUI_FRAME_BORDER;
    }

    return 0;
}

RECT gui_frame_client(uint32_t style, RECT window)
{
    int32_t frame = frame_width(style);
    RECT client = {
        window.left + frame,
        window.top + frame,
        window.right - frame,
        window.bottom - frame,
    };

    if ((style & WS_CAPTION) == WS_CAPTION) {
        client.top += GUI_FRAME_CAPTION;
    }
    if (client.right < client.left) {
        client.right = client.left;
    }
    if (client.bottom < client.top) {
        client.bottom = client.top;
    }

    return client;
}

RECT gui_frame_default_window(uint32_t nth)
{
    int32_t offset = (int32_t) (nth % 8U) * GUI_DEFAULT_CASCADE;
    RECT window = {offset, offset, offset + GUI_DEFAULT_WIDTH, offset + GUI_DEFAULT_HEIGHT};

    return window;
}
