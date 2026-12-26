/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_CLIP_H_
#define _DDRAW_CLIP_H_

#include "ddraw_blit.h"
#include "ddraw_layout.h"

#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * A blit cut to a clipper's rectangles, with nothing of Windows in it: each
 * piece draws the pixels the whole blit would have drawn there, a stretch's
 * among them.
 */

/** @brief The part two rectangles share, and whether there is one */
bool ddraw_clip_meet(const DdrawRect *a, const DdrawRect *b, DdrawRect *shared);

/**
 * @brief Draws the piece of a copy or stretch that lies at (@p left, @p top) of its whole
 *
 * @param piece What of the destination to draw, already inside it
 * @param width The whole destination's width, and @p height its height
 * @param source The whole source, which the piece must not overlap
 */
void ddraw_clip_copy(const DdrawView *piece, uint32_t left, uint32_t top, uint32_t width,
                     uint32_t height, const DdrawView *source, const DdrawKey *key);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_CLIP_H_ */
