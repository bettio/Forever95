/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_CAPS_H_
#define _DDRAW_CAPS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * What IDirectDraw::GetCaps writes (ADR-482): a DDCAPS for the display's
 * driver and one for DirectDraw's own emulation, as words at DDCAPS's
 * offsets. Pure, so the host tests it.
 */

/* DirectX 3's DDCAPS. */
#define DDRAW_CAPS_SIZE_DX3 0x13CU

/* DirectX 5's, with the video port and non-local memory fields after it. */
#define DDRAW_CAPS_SIZE_DX5 0x16CU

#define DDRAW_CAPS_WORDS (DDRAW_CAPS_SIZE_DX5 / 4U)

/* The words of DDCAPS that ours set, by their index. */
#define DDRAW_CAPS_WORD_SIZE 0U
#define DDRAW_CAPS_WORD_CAPS 1U
#define DDRAW_CAPS_WORD_CAPS2 2U
#define DDRAW_CAPS_WORD_CKEY_CAPS 3U
#define DDRAW_CAPS_WORD_FX_CAPS 4U
#define DDRAW_CAPS_WORD_PAL_CAPS 6U
#define DDRAW_CAPS_WORD_VIDEO_TOTAL 15U
#define DDRAW_CAPS_WORD_VIDEO_FREE 16U
#define DDRAW_CAPS_WORD_SURFACE_CAPS 33U

/* The display card's memory our "video memory" stands for. */
#define DDRAW_VIDEO_MEMORY 0x00400000U

typedef enum
{
    DdrawCapsDriver,
    DdrawCapsEmulation
} ddraw_caps_kind_t;

/** @brief Whether GetCaps takes a DDCAPS of @p size */
bool ddraw_caps_size_taken(uint32_t size);

/**
 * @brief The DDCAPS GetCaps writes, its first @p size / 4 words
 *
 * The driver's has the video memory, the emulation's none.
 */
void ddraw_caps_fill(ddraw_caps_kind_t kind, uint32_t size, uint32_t video_total,
                     uint32_t video_free, uint32_t *words);

/**
 * @brief The video memory a display mode leaves for surfaces: the card's
 * @p card bytes (0 where not known) less the screen
 */
uint32_t ddraw_caps_video_total(uint32_t card, uint32_t width, uint32_t height, uint32_t bytes);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_CAPS_H_ */
