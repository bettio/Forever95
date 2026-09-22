/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "lfb.h"

bool lfb_open(const BootFramebuffer *framebuffer, DeviceMap *map, GfxSurface *out,
              const char **reason_out)
{
    /* Indexed colour needs a palette and EGA text is not pixels at all. */
    if (framebuffer->type != BootFramebufferRgb) {
        *reason_out = "not_direct_rgb";
        return false;
    }

    GfxFormat format = {
        .bits_per_pixel = framebuffer->bits_per_pixel,
        .red = {framebuffer->red_shift, framebuffer->red_bits},
        .green = {framebuffer->green_shift, framebuffer->green_bits},
        .blue = {framebuffer->blue_shift, framebuffer->blue_bits},
    };

    gfx_surface_result_t layout = gfx_surface_check_layout(framebuffer->width, framebuffer->height,
                                                           framebuffer->pitch, &format);
    if (layout != GfxSurfaceOk) {
        *reason_out = gfx_surface_result_name(layout);
        return false;
    }

    uint32_t va;
    device_map_error_t mapped =
        device_map_map(map, framebuffer->address, framebuffer->pitch * framebuffer->height, &va);
    if (mapped != DeviceMapOk) {
        *reason_out = device_map_error_name(mapped);
        return false;
    }

    gfx_surface_result_t made = gfx_surface_init(out, (void *) (uintptr_t) va, framebuffer->width,
                                                 framebuffer->height, framebuffer->pitch, &format);
    if (made != GfxSurfaceOk) {
        device_map_unmap(map, va);
        *reason_out = gfx_surface_result_name(made);
        return false;
    }

    return true;
}
