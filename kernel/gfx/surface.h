/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SURFACE_H_
#define _SURFACE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/*
 * A surface is pixels somebody else owns, described well enough to draw on
 * without knowing who (ADR-068). Its row pitch and its channel layout are
 * given, never assumed: a bootloader framebuffer may pad its rows and may
 * order its channels either way. Everything above this header works in
 * GfxColor and never sees how a pixel is stored.
 *
 * Only 32-bit direct colour is accepted for now. Anything else is refused
 * with a reason, so a backend that cannot supply it can report why and the
 * system carries on without a display.
 */

/* Canonical colour: 0x00RRGGBB, whatever the surface stores. */
typedef uint32_t GfxColor;

#define GFX_RGB(r, g, b) ((GfxColor) ((((r) & 0xFFU) << 16) | (((g) & 0xFFU) << 8) | ((b) & 0xFFU)))

#define GFX_COLOR_RED(color) (((color) >> 16) & 0xFFU)
#define GFX_COLOR_GREEN(color) (((color) >> 8) & 0xFFU)
#define GFX_COLOR_BLUE(color) ((color) & 0xFFU)

#define GFX_BYTES_PER_PIXEL 4U

typedef struct
{
    uint8_t shift;
    uint8_t bits;
} GfxChannel;

typedef struct
{
    uint32_t bits_per_pixel;
    GfxChannel red;
    GfxChannel green;
    GfxChannel blue;
} GfxFormat;

typedef struct
{
    uint8_t *pixels;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    GfxFormat format;
    /* The format is gfx_format_xrgb8888's: a stored pixel is its colour, its top byte 0. */
    bool plain;
} GfxSurface;

typedef enum
{
    GfxSurfaceOk,
    GfxSurfaceNoPixels,
    GfxSurfaceEmpty,
    GfxSurfaceUnsupportedDepth,
    GfxSurfaceBadChannel,
    GfxSurfaceOverlappingChannels,
    GfxSurfaceMisaligned,
    GfxSurfacePitchTooSmall,
    GfxSurfaceTooLarge
} gfx_surface_result_t;

/**
 * @brief The layout every memory surface uses, and QEMU's standard VGA offers
 */
const GfxFormat *gfx_format_xrgb8888(void);

/**
 * @brief Describe pixels as a surface, refusing any layout the renderer
 *        cannot draw on
 *
 * @param pixels The first byte of the first row, 4-byte aligned
 * @param pitch Bytes from one row to the next, a multiple of 4 and at least
 *              width pixels
 * @param format Channel positions within a pixel
 * @param[out] out Written only when the result is GfxSurfaceOk
 */
gfx_surface_result_t gfx_surface_init(GfxSurface *out, void *pixels, uint32_t width,
                                      uint32_t height, uint32_t pitch, const GfxFormat *format);

/**
 * @brief Check everything gfx_surface_init does except the pixels themselves
 *
 * A backend uses this before it allocates or maps anything, and can then
 * take pitch * height bytes knowing the product does not overflow.
 */
gfx_surface_result_t gfx_surface_check_layout(uint32_t width, uint32_t height, uint32_t pitch,
                                              const GfxFormat *format);

/**
 * @brief Check a format without any pixels
 *
 * A backend uses this to explain a refusal before it maps anything.
 */
gfx_surface_result_t gfx_format_check(const GfxFormat *format);

/**
 * @brief A short reason for a refusal, for a serial diagnostic
 */
const char *gfx_surface_result_name(gfx_surface_result_t result);

/**
 * @brief How many bytes the surface spans, padding included
 */
uint32_t gfx_surface_size(const GfxSurface *surface);

/**
 * @brief Convert a colour into what the surface stores
 *
 * A channel narrower than 8 bits keeps the colour's top bits.
 */
uint32_t gfx_surface_pack(const GfxSurface *surface, GfxColor color);

/**
 * @brief Convert a stored pixel back into a colour
 *
 * A channel narrower than 8 bits is widened by repeating its bits, so full
 * intensity stays full.
 */
GfxColor gfx_surface_unpack(const GfxSurface *surface, uint32_t pixel);

/**
 * @brief The stored pixels of one row
 */
static inline uint32_t *gfx_surface_row(const GfxSurface *surface, uint32_t y)
{
    return (uint32_t *) (surface->pixels + (size_t) y * surface->pitch);
}

/**
 * @brief Read one pixel back as a colour
 *
 * For checks only: nothing draws a pixel at a time.
 */
GfxColor gfx_surface_read(const GfxSurface *surface, uint32_t x, uint32_t y);

#ifdef __cplusplus
}
#endif

#endif /* _SURFACE_H_ */
