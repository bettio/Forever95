/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_palette.h"

#define KNOWN_FLAGS                                                                                \
    (DDRAW_PALETTE_4BIT | DDRAW_PALETTE_8BIT | DDRAW_PALETTE_INITIALIZE | DDRAW_PALETTE_ALLOW256)

/* The system's colours, half at each end of its palette. */
#define SYSTEM_ENDS 10U

static const DdrawPaletteEntry system_first[SYSTEM_ENDS] = {
    {0x00, 0x00, 0x00, 0}, {0x80, 0x00, 0x00, 0}, {0x00, 0x80, 0x00, 0}, {0x80, 0x80, 0x00, 0},
    {0x00, 0x00, 0x80, 0}, {0x80, 0x00, 0x80, 0}, {0x00, 0x80, 0x80, 0}, {0xC0, 0xC0, 0xC0, 0},
    {0xC0, 0xDC, 0xC0, 0}, {0xA6, 0xCA, 0xF0, 0},
};

static const DdrawPaletteEntry system_last[SYSTEM_ENDS] = {
    {0xFF, 0xFB, 0xF0, 0}, {0xA0, 0xA0, 0xA4, 0}, {0x80, 0x80, 0x80, 0}, {0xFF, 0x00, 0x00, 0},
    {0x00, 0xFF, 0x00, 0}, {0xFF, 0xFF, 0x00, 0}, {0x00, 0x00, 0xFF, 0}, {0xFF, 0x00, 0xFF, 0},
    {0x00, 0xFF, 0xFF, 0}, {0xFF, 0xFF, 0xFF, 0},
};

/*
 * One depth and nothing Windows 95 refuses: it wants 4 or 8 bits, takes
 * ALLOW256 beside 8 bits only, and refuses PRIMARYSURFACE (Q122PAL). The
 * other flags of DirectX 3 are refused here too, PROVISIONAL.
 */
uint32_t ddraw_palette_size(uint32_t flags)
{
    if ((flags & ~KNOWN_FLAGS) != 0) {
        return 0;
    }
    switch (flags & ~DDRAW_PALETTE_INITIALIZE) {
    case DDRAW_PALETTE_4BIT:
        return 16;
    case DDRAW_PALETTE_8BIT:
    case DDRAW_PALETTE_8BIT | DDRAW_PALETTE_ALLOW256:
        return DDRAW_PALETTE_COLOURS;
    default:
        return 0;
    }
}

/* INITIALIZE asks for something once, and is not said again (Q122PAL). */
uint32_t ddraw_palette_caps(uint32_t flags)
{
    return flags & ~DDRAW_PALETTE_INITIALIZE;
}

bool ddraw_palette_range(uint32_t size, uint32_t first, uint32_t count)
{
    return count != 0 && first < size && count <= size - first;
}

void ddraw_palette_keep_ends(uint32_t caps, DdrawPaletteEntry *entries)
{
    if ((caps & DDRAW_PALETTE_8BIT) == 0 || (caps & DDRAW_PALETTE_ALLOW256) != 0) {
        return;
    }
    entries[0] = system_first[0];
    entries[DDRAW_PALETTE_COLOURS - 1U] = system_last[SYSTEM_ENDS - 1U];
}

/*
 * Between the system's twenty colours Windows 95's default palette runs
 * through seven reds, seven greens and five blues, 3Fh and up in steps of
 * 20h, leaving out the first (the picture Q122PAL holds last).
 */
DdrawPaletteEntry ddraw_palette_system(uint32_t index)
{
    DdrawPaletteEntry entry;

    if (index < SYSTEM_ENDS) {
        return system_first[index];
    }
    if (index >= DDRAW_PALETTE_COLOURS - SYSTEM_ENDS) {
        return system_last[(index - (DDRAW_PALETTE_COLOURS - SYSTEM_ENDS)) % SYSTEM_ENDS];
    }
    index -= SYSTEM_ENDS - 1U;
    entry.red = (uint8_t) (0x3FU + index % 7U * 0x20U);
    entry.green = (uint8_t) (0x3FU + index / 7U % 7U * 0x20U);
    entry.blue = (uint8_t) (0x3FU + index / 49U * 0x20U);
    entry.flags = 0;
    return entry;
}

uint32_t ddraw_palette_xrgb(DdrawPaletteEntry entry)
{
    return (uint32_t) entry.red << 16 | (uint32_t) entry.green << 8 | entry.blue;
}
