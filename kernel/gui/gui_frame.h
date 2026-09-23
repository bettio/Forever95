/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_FRAME_H_
#define _GUI_FRAME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "user32_abi.h"

/*
 * The geometry of a top-level window's frame, as Windows 95 measured it at
 * 640x480 (Q06METR, MEASURED_OSR2). What the frame looks like is the theme's
 * business; how much room it takes decides the client rectangle a program is
 * told about, and that has to be Windows 95's.
 */
#define GUI_SCREEN_WIDTH 640
#define GUI_SCREEN_HEIGHT 480

/* SM_CXFRAME, SM_CXDLGFRAME, SM_CXBORDER. */
#define GUI_FRAME_THICK 4
#define GUI_FRAME_DIALOG 3
#define GUI_FRAME_BORDER 1

/* SM_CYCAPTION: an 18-pixel caption and the line below it. */
#define GUI_FRAME_CAPTION 19

/* Where CW_USEDEFAULT puts the first window, and how far each next one moves. */
#define GUI_DEFAULT_WIDTH 480
#define GUI_DEFAULT_HEIGHT 321
#define GUI_DEFAULT_CASCADE 22

/* WM_GETMINMAXINFO's defaults for a sizeable window: the frame just off screen. */
#define GUI_MINMAX_MAX_WIDTH (GUI_SCREEN_WIDTH + 2 * GUI_FRAME_THICK)
#define GUI_MINMAX_MAX_HEIGHT (GUI_SCREEN_HEIGHT + 2 * GUI_FRAME_THICK)
#define GUI_MINMAX_MAX_POSITION (-GUI_FRAME_THICK)
#define GUI_MINMAX_MIN_TRACK_WIDTH 112
#define GUI_MINMAX_MIN_TRACK_HEIGHT 27
#define GUI_MINMAX_MAX_TRACK_WIDTH (GUI_MINMAX_MAX_WIDTH + GUI_FRAME_THICK)
#define GUI_MINMAX_MAX_TRACK_HEIGHT (GUI_MINMAX_MAX_HEIGHT + GUI_FRAME_THICK)

/* CW_USEDEFAULT, as CreateWindowExA receives it. */
#define GUI_USE_DEFAULT ((int32_t) 0x80000000)

/**
 * @brief The style a top-level window really has
 *
 * A top-level window that is not a pop-up always has a caption, whatever it
 * asked for, as in Win32. A child keeps the style it asked for.
 */
uint32_t gui_frame_top_level_style(uint32_t style);

/**
 * @brief The extended style Windows 95 adds to what a program asked for
 *
 * A window with a caption or a sizing frame gets WS_EX_WINDOWEDGE (Q01CREAT).
 */
uint32_t gui_frame_ex_style(uint32_t style, uint32_t ex_style);

/**
 * @brief The client rectangle a window rectangle leaves for a style
 *
 * Matches Windows 95's AdjustWindowRect for every style measured: a sizing
 * frame of 4, a dialog frame of 3, a border of 1, and a caption of 19.
 */
RECT gui_frame_client(uint32_t style, RECT window);

/**
 * @brief Where CW_USEDEFAULT puts the nth top-level window
 */
RECT gui_frame_default_window(uint32_t nth);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_FRAME_H_ */
