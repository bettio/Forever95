/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_MODES_H_
#define _DDRAW_MODES_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * The display modes IDirectDraw::EnumDisplayModes lists (ADR-482): every
 * size the display offers, each at the depths DirectDraw's surfaces can be
 * shown at. Pure, so the host tests it.
 */

/* As many modes as a list holds: 32 of the display's sizes, each at every depth. */
#define DDRAW_MODES_DEPTHS 3U
#define DDRAW_MODES_MAX (32U * DDRAW_MODES_DEPTHS)

/* A DDSURFACEDESC's flags that name a filter's fields, as ddraw.h's DDSD_. */
#define DDRAW_MODE_HEIGHT 0x00000002U
#define DDRAW_MODE_WIDTH 0x00000004U
#define DDRAW_MODE_PIXELFORMAT 0x00001000U
#define DDRAW_MODE_REFRESHRATE 0x00040000U

typedef struct DdrawMode
{
    uint32_t width;
    uint32_t height;
    uint32_t bits;
    uint32_t refresh;
} DdrawMode;

/**
 * @brief The modes for the display's sizes, given as they are listed
 *
 * Each size once, in the order it first comes, at 8, 16 and then 32 bits.
 *
 * @return How many modes were written, at most @p capacity
 */
uint32_t ddraw_modes_list(const uint32_t *widths, const uint32_t *heights, uint32_t sizes,
                          DdrawMode *modes, uint32_t capacity);

/**
 * @brief Whether a mode is one a filter asks for: the fields its flags name
 */
bool ddraw_modes_match(const DdrawMode *mode, uint32_t flags, const DdrawMode *filter);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_MODES_H_ */
