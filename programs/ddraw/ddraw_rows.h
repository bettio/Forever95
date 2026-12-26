/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_ROWS_H_
#define _DDRAW_ROWS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Rows kept the same in a surface and in the DIB section its DC draws on,
 * with nothing of Windows in it: only what differs is written, as a page
 * written is one GDI, or the screen, reads again.
 */

/** @brief Copies each of @p height rows of @p bytes that differs */
void ddraw_rows_changed(uint8_t *to, uint32_t to_pitch, const uint8_t *from, uint32_t from_pitch,
                        uint32_t bytes, uint32_t height);

/**
 * @brief Copies the indexes that name another colour than the ones they replace
 *
 * GDI draws in colours, and gives a pixel it drew over with its own colour
 * the first index of that colour: the program's own index stays there.
 *
 * @param colours What each of the 256 indexes shows
 */
void ddraw_rows_drawn(uint8_t *to, uint32_t to_pitch, const uint8_t *from, uint32_t from_pitch,
                      uint32_t width, uint32_t height, const uint32_t *colours);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_ROWS_H_ */
