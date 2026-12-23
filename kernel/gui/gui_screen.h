/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_SCREEN_H_
#define _GUI_SCREEN_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "user32_abi.h"

/*
 * The screen's size. A display server can change it while the system runs
 * (ADR-405), so it is a value, not a constant: the boot's 640x480 until the
 * desktop's surface says otherwise.
 */
#define GUI_SCREEN_BOOT_WIDTH 640
#define GUI_SCREEN_BOOT_HEIGHT 480

/** @brief The screen is now @p width by @p height pixels. */
void gui_screen_set(int32_t width, int32_t height);

int32_t gui_screen_width(void);
int32_t gui_screen_height(void);

/** @brief The whole screen, 0,0 to its width and height. */
RECT gui_screen_rect(void);

/**
 * @brief Where a window goes as the work area changes with the screen's size
 *
 * It moves in proportion and keeps its size, is pushed inside the new area,
 * from its right and bottom first, and is cut where it is still too large.
 * One that covered the old area and starts no lower or further right than the
 * new one covers it with the same overhang, where both sides grew: a window
 * as large as the screen is as large as the new one, and as large as the work
 * area on the way back. Every rectangle Q105SWCH measured, there and back
 * twice, comes out of it; any other case is PROVISIONAL.
 *
 * @param rect The window, on the screen
 * @param from The work area until now
 * @param to The work area from now on
 */
RECT gui_screen_replace(RECT rect, RECT from, RECT to);

/**
 * @brief Where a maximized window goes in a work area, from what it answered
 *        when it was asked how large it may be
 *
 * One with a caption whose answer covers the whole area fills it, its border
 * past the edges as far as it asked for; any other goes where it said, however
 * small: a program that keeps its window within a buffer is not grown past it.
 *
 * @param asked The place and size it answered, on the screen
 */
RECT gui_screen_maximized(RECT asked, RECT work, bool captioned);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_SCREEN_H_ */
