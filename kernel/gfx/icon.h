/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GFX_ICON_H_
#define _GFX_ICON_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define GFX_ICON_SIZE 32U

/* A pixel's colour is drawn only with this bit set; without it the screen shows through. */
#define GFX_ICON_OPAQUE 0x01000000U

typedef enum gfx_icon_id_t
{
    GfxIconHand,
    GfxIconQuestion,
    GfxIconExclamation,
    GfxIconAsterisk,
    GfxIconCount
} gfx_icon_id_t;

/* A system icon: 32 rows of 32 pixels, top row first, each 0x01RRGGBB or 0. */
typedef struct GfxIcon
{
    uint32_t pixels[GFX_ICON_SIZE * GFX_ICON_SIZE];
} GfxIcon;

/**
 * @brief One of the system icons, as the build converted it
 *
 * The pictures are the project's own, or Windows 95's in a build made with
 * FOREVER95_WIN95_ASSETS.
 */
const GfxIcon *gfx_icon_system(gfx_icon_id_t id);

/**
 * @brief Whether a pixel of an icon is drawn, and in what colour
 *
 * @param icon The icon.
 * @param x Column, below GFX_ICON_SIZE.
 * @param y Row, below GFX_ICON_SIZE.
 * @param color_out The pixel's 0xRRGGBB when it is drawn.
 * @return Whether the pixel covers what is under it.
 */
bool gfx_icon_pixel(const GfxIcon *icon, uint32_t x, uint32_t y, uint32_t *color_out);

/**
 * @brief How long a row's run of one colour is from a column
 *
 * Drawing an icon one run at a time lets each run be clipped like a fill.
 * A transparent run is as long as the transparency lasts.
 */
uint32_t gfx_icon_run(const GfxIcon *icon, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif /* _GFX_ICON_H_ */
