/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "surface.h"

#define CHANNELS 0x00FFFFFFU

static const GfxFormat xrgb8888 = {
    .bits_per_pixel = 32,
    .red = {16, 8},
    .green = {8, 8},
    .blue = {0, 8},
};

const GfxFormat *gfx_format_xrgb8888(void)
{
    return &xrgb8888;
}

static bool same_channel(GfxChannel a, GfxChannel b)
{
    return a.shift == b.shift && a.bits == b.bits;
}

static bool channel_fits(GfxChannel channel, uint32_t bits_per_pixel)
{
    return channel.bits >= 1 && channel.bits <= 8 &&
           (uint32_t) channel.shift + channel.bits <= bits_per_pixel;
}

static uint32_t channel_mask(GfxChannel channel)
{
    return ((1U << channel.bits) - 1U) << channel.shift;
}

gfx_surface_result_t gfx_format_check(const GfxFormat *format)
{
    if (format->bits_per_pixel != 32) {
        return GfxSurfaceUnsupportedDepth;
    }

    if (!channel_fits(format->red, 32) || !channel_fits(format->green, 32) ||
        !channel_fits(format->blue, 32)) {
        return GfxSurfaceBadChannel;
    }

    uint32_t red = channel_mask(format->red);
    uint32_t green = channel_mask(format->green);
    uint32_t blue = channel_mask(format->blue);

    if ((red & green) != 0 || (red & blue) != 0 || (green & blue) != 0) {
        return GfxSurfaceOverlappingChannels;
    }

    return GfxSurfaceOk;
}

gfx_surface_result_t gfx_surface_check_layout(uint32_t width, uint32_t height, uint32_t pitch,
                                              const GfxFormat *format)
{
    if (width == 0 || height == 0) {
        return GfxSurfaceEmpty;
    }

    gfx_surface_result_t format_result = gfx_format_check(format);
    if (format_result != GfxSurfaceOk) {
        return format_result;
    }

    /* Rows are written a whole pixel at a time. */
    if ((pitch % GFX_BYTES_PER_PIXEL) != 0) {
        return GfxSurfaceMisaligned;
    }

    if (width > pitch / GFX_BYTES_PER_PIXEL) {
        return GfxSurfacePitchTooSmall;
    }

    if (height > UINT32_MAX / pitch) {
        return GfxSurfaceTooLarge;
    }

    return GfxSurfaceOk;
}

gfx_surface_result_t gfx_surface_init(GfxSurface *out, void *pixels, uint32_t width,
                                      uint32_t height, uint32_t pitch, const GfxFormat *format)
{
    if (pixels == NULL) {
        return GfxSurfaceNoPixels;
    }

    gfx_surface_result_t layout = gfx_surface_check_layout(width, height, pitch, format);
    if (layout != GfxSurfaceOk) {
        return layout;
    }

    if (((uintptr_t) pixels % GFX_BYTES_PER_PIXEL) != 0) {
        return GfxSurfaceMisaligned;
    }

    out->pixels = pixels;
    out->width = width;
    out->height = height;
    out->pitch = pitch;
    out->format = *format;
    out->plain = same_channel(format->red, xrgb8888.red) &&
                 same_channel(format->green, xrgb8888.green) &&
                 same_channel(format->blue, xrgb8888.blue);

    return GfxSurfaceOk;
}

const char *gfx_surface_result_name(gfx_surface_result_t result)
{
    switch (result) {
    case GfxSurfaceOk:
        return "ok";
    case GfxSurfaceNoPixels:
        return "no_pixels";
    case GfxSurfaceEmpty:
        return "empty";
    case GfxSurfaceUnsupportedDepth:
        return "unsupported_depth";
    case GfxSurfaceBadChannel:
        return "bad_channel";
    case GfxSurfaceOverlappingChannels:
        return "overlapping_channels";
    case GfxSurfaceMisaligned:
        return "misaligned";
    case GfxSurfacePitchTooSmall:
        return "pitch_too_small";
    case GfxSurfaceTooLarge:
        return "too_large";
    }

    return "unknown";
}

uint32_t gfx_surface_size(const GfxSurface *surface)
{
    return surface->pitch * surface->height;
}

static uint32_t pack_channel(uint32_t value, GfxChannel channel)
{
    return (value >> (8U - channel.bits)) << channel.shift;
}

uint32_t gfx_surface_pack(const GfxSurface *surface, GfxColor color)
{
    const GfxFormat *format = &surface->format;

    if (surface->plain) {
        return color & CHANNELS;
    }

    return pack_channel(GFX_COLOR_RED(color), format->red) |
           pack_channel(GFX_COLOR_GREEN(color), format->green) |
           pack_channel(GFX_COLOR_BLUE(color), format->blue);
}

static uint32_t unpack_channel(uint32_t pixel, GfxChannel channel)
{
    uint32_t value = (pixel >> channel.shift) & ((1U << channel.bits) - 1U);
    uint32_t wide = 0;

    for (int filled = 0; filled < 8; filled += channel.bits) {
        wide = (wide << channel.bits) | value;
    }

    /* The loop overshoots 8 bits whenever the width does not divide 8. */
    uint32_t total = ((8U + channel.bits - 1U) / channel.bits) * channel.bits;

    return (wide >> (total - 8U)) & 0xFFU;
}

GfxColor gfx_surface_unpack(const GfxSurface *surface, uint32_t pixel)
{
    const GfxFormat *format = &surface->format;

    if (surface->plain) {
        return pixel & CHANNELS;
    }

    return GFX_RGB(unpack_channel(pixel, format->red), unpack_channel(pixel, format->green),
                   unpack_channel(pixel, format->blue));
}

GfxColor gfx_surface_read(const GfxSurface *surface, uint32_t x, uint32_t y)
{
    return gfx_surface_unpack(surface, gfx_surface_row(surface, y)[x]);
}
