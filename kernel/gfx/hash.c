/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "hash.h"

/* Pixels converted per update, to keep the buffer on the stack small. */
#define CHUNK_PIXELS 64U

void gfx_surface_hash(const GfxSurface *surface, uint8_t digest[SHA256_DIGEST_SIZE])
{
    Sha256 hash;
    uint8_t rgb[CHUNK_PIXELS * 3];

    sha256_init(&hash);

    for (uint32_t y = 0; y < surface->height; y++) {
        const uint32_t *row = gfx_surface_row(surface, y);

        for (uint32_t x = 0; x < surface->width;) {
            uint32_t count = surface->width - x;
            if (count > CHUNK_PIXELS) {
                count = CHUNK_PIXELS;
            }

            for (uint32_t i = 0; i < count; i++) {
                GfxColor color = gfx_surface_unpack(surface, row[x + i]);
                rgb[i * 3] = (uint8_t) GFX_COLOR_RED(color);
                rgb[i * 3 + 1] = (uint8_t) GFX_COLOR_GREEN(color);
                rgb[i * 3 + 2] = (uint8_t) GFX_COLOR_BLUE(color);
            }

            sha256_update(&hash, rgb, count * 3U);
            x += count;
        }
    }

    sha256_final(&hash, digest);
}
