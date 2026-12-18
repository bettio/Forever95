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

#ifdef __cplusplus
}
#endif

#endif /* _GUI_SCREEN_H_ */
