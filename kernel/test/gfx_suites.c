/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gfx_suites.h"

#include "gfx_scene.h"
#include "hash.h"
#include "libk.h"
#include "memfb.h"
#include "qemu_test.h"
#include "serial.h"

#define MEMFB_SUITE "gfx.memfb"

/* Sixteen pixels of padding per row, which nothing may draw into or hash. */
#define PADDED_PITCH (GFX_SCENE_WIDTH * GFX_BYTES_PER_PIXEL + 64U)

static void hex_of(const GfxSurface *surface, char hex[SHA256_HEX_SIZE])
{
    uint8_t digest[SHA256_DIGEST_SIZE];

    gfx_surface_hash(surface, digest);
    sha256_to_hex(digest, hex);
}

/* The line the build holds the frame to (ADR-070). */
static void report_frame_hash(const char *scene, const GfxSurface *surface, const char *hex)
{
    serial_write("GUI_FRAME_HASH: scene=");
    serial_write(scene);
    serial_write(" fmt=rgb24 w=");
    serial_write_dec(surface->width);
    serial_write(" h=");
    serial_write_dec(surface->height);
    serial_write(" sha256=");
    serial_write(hex);
    serial_putc('\n');
}

static bool probe_scene(const GfxSurface *surface)
{
    int failed = -1;
    bool probed = gfx_scene_probe_primitives(surface, &failed);

    if (!probed) {
        serial_write("DEBUG: scene_probe_failed=");
        serial_write_dec((uint32_t) failed);
        serial_putc('\n');
    }

    return probed;
}

static bool padding_untouched(const GfxSurface *surface, uint32_t sentinel)
{
    uint32_t words = (surface->pitch / GFX_BYTES_PER_PIXEL) - surface->width;

    for (uint32_t y = 0; y < surface->height; y++) {
        const uint32_t *padding = gfx_surface_row(surface, y) + surface->width;
        for (uint32_t i = 0; i < words; i++) {
            if (padding[i] != sentinel) {
                return false;
            }
        }
    }

    return true;
}

/*
 * Scene A on a memory surface: the pixels the scene's geometry implies, one
 * hash however often and wherever it is drawn, and every byte of memory back
 * afterwards.
 */
static void run_memfb_checks(const SuiteContext *context)
{
    uint64_t free_before = phys_available_bytes(context->allocator);
    MemFb tight;
    MemFb padded;

    bool created = memfb_create(context->allocator, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT,
                                GFX_SCENE_WIDTH * GFX_BYTES_PER_PIXEL, &tight) == MemFbOk;
    qemu_test_check("memfb_created", created);
    if (!created) {
        return;
    }

    gfx_scene_draw_primitives(&tight.surface);
    qemu_test_check("scene_probes", probe_scene(&tight.surface));

    char first[SHA256_HEX_SIZE];
    hex_of(&tight.surface, first);
    report_frame_hash("primitives", &tight.surface, first);

    /* Drawn again over something else, it must come out the same. */
    memset(tight.surface.pixels, 0x5A, gfx_surface_size(&tight.surface));
    gfx_scene_draw_primitives(&tight.surface);
    char again[SHA256_HEX_SIZE];
    hex_of(&tight.surface, again);
    qemu_test_check("hash_repeatable", strcmp(first, again) == 0);

    bool padded_created = memfb_create(context->allocator, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT,
                                       PADDED_PITCH, &padded) == MemFbOk;
    if (padded_created) {
        memset(padded.surface.pixels, 0xA5, gfx_surface_size(&padded.surface));
        gfx_scene_draw_primitives(&padded.surface);

        char padded_hex[SHA256_HEX_SIZE];
        hex_of(&padded.surface, padded_hex);
        qemu_test_check("hash_pitch_independent", strcmp(first, padded_hex) == 0);
        qemu_test_check("padding_untouched", padding_untouched(&padded.surface, 0xA5A5A5A5U));
        memfb_destroy(context->allocator, &padded);
    } else {
        qemu_test_check("hash_pitch_independent", false);
    }

    memfb_destroy(context->allocator, &tight);
    qemu_test_check("memfb_released", phys_available_bytes(context->allocator) == free_before);
}

bool gfx_suites_run(const char *name, const SuiteContext *context)
{
    if (strcmp(name, MEMFB_SUITE) == 0) {
        run_memfb_checks(context);
    } else {
        return false;
    }

    return true;
}
