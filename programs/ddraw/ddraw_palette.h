/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_PALETTE_H_
#define _DDRAW_PALETTE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * DirectDraw's palettes as numbers, with nothing of Windows in it: which
 * flags make one, which entries a call may reach, and what colour each byte
 * of a 256-colour screen shows. Pure, so the host tests it.
 */

#define DDRAW_PALETTE_COLOURS 256U

/* A palette's flags, as ddraw.h's DDPCAPS_. */
#define DDRAW_PALETTE_4BIT 0x00000001U
#define DDRAW_PALETTE_8BIT 0x00000004U
#define DDRAW_PALETTE_INITIALIZE 0x00000008U
#define DDRAW_PALETTE_ALLOW256 0x00000040U

/* An entry as a program hands it over: PALETTEENTRY's four bytes. */
typedef struct DdrawPaletteEntry
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;
    uint8_t flags;
} DdrawPaletteEntry;

/** @brief How many entries a palette made with @p flags has, 0 for flags that make none */
uint32_t ddraw_palette_size(uint32_t flags);

/** @brief The flags such a palette says it has */
uint32_t ddraw_palette_caps(uint32_t flags);

/** @brief Whether a call may reach @p count entries from @p first in a palette of @p size */
bool ddraw_palette_range(uint32_t size, uint32_t first, uint32_t count);

/** @brief Puts black and white back at the ends of a palette that may not have them otherwise */
void ddraw_palette_keep_ends(uint32_t caps, DdrawPaletteEntry *entries);

/** @brief The colour a 256-colour screen with no palette shows for a byte */
DdrawPaletteEntry ddraw_palette_system(uint32_t index);

/** @brief An entry's colour as the display takes it, 0x00RRGGBB */
uint32_t ddraw_palette_xrgb(DdrawPaletteEntry entry);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_PALETTE_H_ */
