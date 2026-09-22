/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include "gfx_scene.h"
#include "hash.h"

#include <stdio.h>
#include <stdlib.h>

/*
 * The guest draws the same scene with a 32-bit freestanding compiler, and the
 * build holds both to one hash. A difference between them is a portability
 * bug in the renderer, not a matter of taste.
 */
#ifndef FOREVER95_SCENE_PRIMITIVES_SHA256
#error "the build passes the scene's pinned hash"
#endif

#define PADDED_PITCH (GFX_SCENE_WIDTH * 4 + 64)

static uint32_t tight[GFX_SCENE_WIDTH * GFX_SCENE_HEIGHT];
static uint32_t padded[(PADDED_PITCH / 4) * GFX_SCENE_HEIGHT];

static void hex_of(const GfxSurface *surface, char hex[SHA256_HEX_SIZE])
{
    uint8_t digest[SHA256_DIGEST_SIZE];

    gfx_surface_hash(surface, digest);
    sha256_to_hex(digest, hex);
}

/* FOREVER95_SCENE_PPM=<path> writes the frame out, to be looked at. */
static void write_ppm(const GfxSurface *surface)
{
    const char *path = getenv("FOREVER95_SCENE_PPM");
    if (path == NULL) {
        return;
    }

    FILE *file = fopen(path, "wb");
    if (file == NULL) {
        return;
    }

    fprintf(file, "P6\n%u %u\n255\n", (unsigned) surface->width, (unsigned) surface->height);
    for (uint32_t y = 0; y < surface->height; y++) {
        for (uint32_t x = 0; x < surface->width; x++) {
            GfxColor color = gfx_surface_read(surface, x, y);
            fputc((int) GFX_COLOR_RED(color), file);
            fputc((int) GFX_COLOR_GREEN(color), file);
            fputc((int) GFX_COLOR_BLUE(color), file);
        }
    }
    fclose(file);
}

void test_gfx_scene(void)
{
    GfxSurface surface;
    char hex[SHA256_HEX_SIZE];
    int failed = -1;

    gfx_surface_init(&surface, tight, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT, GFX_SCENE_WIDTH * 4,
                     gfx_format_xrgb8888());
    gfx_scene_draw_primitives(&surface);
    write_ppm(&surface);

    bool probed = gfx_scene_probe_primitives(&surface, &failed);
    if (!probed) {
        printf("  scene probe %d failed\n", failed);
    }
    host_expect("scene probes", probed);

    hex_of(&surface, hex);
    host_expect_string("scene hash as pinned", hex, FOREVER95_SCENE_PRIMITIVES_SHA256);

    gfx_surface_init(&surface, padded, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT, PADDED_PITCH,
                     gfx_format_xrgb8888());
    gfx_scene_draw_primitives(&surface);
    hex_of(&surface, hex);
    host_expect_string("padded scene hash as pinned", hex, FOREVER95_SCENE_PRIMITIVES_SHA256);
}
