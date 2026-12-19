/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_chain.h"

#define CHAIN_PLACES                                                                               \
    (DDRAW_CHAIN_BACKBUFFER | DDRAW_CHAIN_FRONTBUFFER | DDRAW_CHAIN_PRIMARYSURFACE |               \
     DDRAW_CHAIN_VISIBLE)

/*
 * Every buffer keeps what the chain was asked for, FLIP, COMPLEX and
 * 3DDEVICE among it, and lies in video memory; only the front is the
 * screen, and only the first back buffer is the back buffer. PROVISIONAL
 * until Q106FULL's chain cases.
 */
uint32_t ddraw_chain_caps(uint32_t asked, uint32_t index)
{
    uint32_t caps = (asked & ~CHAIN_PLACES) | DDRAW_CHAIN_VIDEOMEMORY;

    if (index == 0) {
        return caps | DDRAW_CHAIN_PRIMARYSURFACE | DDRAW_CHAIN_FRONTBUFFER | DDRAW_CHAIN_VISIBLE;
    }
    if (index == 1) {
        return caps | DDRAW_CHAIN_BACKBUFFER;
    }
    return caps;
}

/* The front is the screen a card shows, so only the back buffers take its memory. */
bool ddraw_chain_fits(uint32_t backs, uint32_t size, uint32_t free)
{
    return size != 0 && backs <= free / size;
}

/* Every cap asked for, none of them a match for nothing. */
bool ddraw_chain_matches(uint32_t caps, uint32_t wanted)
{
    return (caps & wanted) == wanted;
}

/*
 * Along the chain each buffer takes the next one's memory and the last back
 * buffer the front's; a flip to a buffer changes the front's memory and that
 * buffer's places. PROVISIONAL until Q106FULL's flips.
 */
uint32_t ddraw_chain_flipped(uint32_t count, uint32_t index, uint32_t target)
{
    if (target == 0) {
        return index + 1U < count ? index + 1U : 0;
    }
    if (index == 0) {
        return target;
    }
    return index == target ? 0 : index;
}
