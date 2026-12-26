/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ddraw_clip.h"

static int32_t larger(int32_t a, int32_t b)
{
    return a > b ? a : b;
}

static int32_t smaller(int32_t a, int32_t b)
{
    return a < b ? a : b;
}

bool ddraw_clip_meet(const DdrawRect *a, const DdrawRect *b, DdrawRect *shared)
{
    shared->left = larger(a->left, b->left);
    shared->top = larger(a->top, b->top);
    shared->right = smaller(a->right, b->right);
    shared->bottom = smaller(a->bottom, b->bottom);
    return shared->left < shared->right && shared->top < shared->bottom;
}

void ddraw_clip_copy(const DdrawView *piece, uint32_t left, uint32_t top, uint32_t width,
                     uint32_t height, const DdrawView *source, const DdrawKey *key)
{
    uint32_t bytes = piece->bytes_per_pixel;
    DdrawView from = *source;
    DdrawView to = *piece;

    if (width == source->width && height == source->height) {
        from.pixels += top * source->pitch + left * bytes;
        from.width = piece->width;
        from.height = piece->height;
        ddraw_blit_copy(piece, &from, key);
        return;
    }
    /* A stretch a pixel at a time, each from where the whole one takes it. */
    from.width = 1;
    from.height = 1;
    to.width = 1;
    to.height = 1;
    for (uint32_t y = 0; y < piece->height; y++) {
        const uint8_t *row = source->pixels + (top + y) * source->height / height * source->pitch;

        for (uint32_t x = 0; x < piece->width; x++) {
            from.pixels = (uint8_t *) row + (left + x) * source->width / width * bytes;
            to.pixels = piece->pixels + y * piece->pitch + x * bytes;
            ddraw_blit_copy(&to, &from, key);
        }
    }
}
