/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The text screen of Setup's DOS stage, in the manner of DOS's own setup
 * programs: white on blue, the title at the top, the keys that answer the
 * screen in a gray bar at the bottom. Written straight into the colour text
 * mode's memory, 80 columns by 25 rows.
 */

#ifndef _SCREEN_H_
#define _SCREEN_H_

#include <stdint.h>

#define SCREEN_ROWS 25U
#define SCREEN_COLUMNS 80U
/* Where a screen's text starts, and how wide it runs. */
#define SCREEN_LEFT 4U
#define SCREEN_WIDTH 72U

/**
 * @brief A new screen: blue, the title, and @p keys in the bar
 */
void screen_start(const char *keys);

/**
 * @brief Text from @p row down, broken between words at the screen's width
 * @return The row after its last line
 */
uint32_t screen_text(uint32_t row, const char *text);

/**
 * @brief One line at @p row, cut at the screen's width, the line's old text gone
 */
void screen_line(uint32_t row, const char *text);

/**
 * @brief The screen as DOS leaves it to its prompt: gray on black, empty
 */
void screen_end(void);

#endif
