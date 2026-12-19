/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_BLIT_H_
#define _DDRAW_BLIT_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What DirectDraw's Blt does to pixels (ADR-482), with nothing of Windows in
 * it: a fill, a copy, a stretch, a source key. Each works on views, parts
 * of surfaces already checked to lie inside them, and makes no call: a
 * program blits many times a frame.
 */

/* A part of a surface: its first pixel, the bytes from one row to the next, its size. */
typedef struct DdrawView
{
    uint8_t *pixels;
    uint32_t pitch;
    uint32_t width;
    uint32_t height;
    uint32_t bytes_per_pixel;
} DdrawView;

/*
 * A source key: a source pixel whose colour, with the bits no colour has
 * left out, lies from @p low to @p high is not copied.
 */
typedef struct DdrawKey
{
    uint32_t low;
    uint32_t high;
    uint32_t mask;
} DdrawKey;

/**
 * @brief Fills a view with a colour given in its own format
 *
 * @param colour The pixel's value, its low bytes written as the pixel's bytes
 */
void ddraw_blit_fill(const DdrawView *destination, uint32_t colour);

/**
 * @brief Copies a view of the same size and format into another, with a source key or none
 *
 * The two may overlap within one surface of one pitch: each pixel is read
 * before it can be written over, as memmove reads its bytes.
 */
void ddraw_blit_copy(const DdrawView *destination, const DdrawView *source, const DdrawKey *key);

/**
 * @brief Copies a view of one size into a view of another, the source pixel each takes the
 *        nearest at or before its place
 *
 * The two must not overlap; a copy within one surface goes through a view of its own first.
 */
void ddraw_blit_stretch(const DdrawView *destination, const DdrawView *source, const DdrawKey *key);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_BLIT_H_ */
