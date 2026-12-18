/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * VBE's blocks as its calls fill them (ADR-403), and the mode a desktop is
 * shown in. Pure: the driver fills the blocks through the BIOS.
 */

#include "vbe.h"

#include <stddef.h>

/* The information block's fields. */
#define INFO_VERSION 0x04U
#define INFO_MODES 0x0EU
#define INFO_MEMORY 0x12U

/* A mode's. */
#define MODE_ATTRIBUTES 0x00U
#define MODE_PITCH 0x10U
#define MODE_WIDTH 0x12U
#define MODE_HEIGHT 0x14U
#define MODE_BITS 0x19U
#define MODE_MODEL 0x1BU
#define MODE_RED 0x1FU
#define MODE_BASE 0x28U
#define MODE_LINEAR_PITCH 0x32U
#define MODE_LINEAR_RED 0x36U

#define ATTRIBUTE_SUPPORTED 0x0001U
#define ATTRIBUTE_GRAPHICS 0x0010U
#define ATTRIBUTE_LINEAR 0x0080U
#define MODEL_DIRECT 6U
#define VERSION_3 0x0300U
#define FIELD_BITS_MAX 8U

static uint16_t read_u16(const uint8_t *block, uint32_t at)
{
    return (uint16_t) (block[at] | (block[at + 1U] << 8));
}

static uint32_t read_u32(const uint8_t *block, uint32_t at)
{
    return (uint32_t) read_u16(block, at) | ((uint32_t) read_u16(block, at + 2U) << 16);
}

bool vbe_info_parse(const uint8_t block[VBE_INFO_BLOCK_SIZE], VbeInfo *out)
{
    if (block[0] != 'V' || block[1] != 'E' || block[2] != 'S' || block[3] != 'A') {
        return false;
    }
    out->version = read_u16(block, INFO_VERSION);
    out->modes = read_u32(block, INFO_MODES);
    out->memory_kib = (uint32_t) read_u16(block, INFO_MEMORY) * 64U;

    return true;
}

static void read_fields(const uint8_t *block, uint32_t at, VbeMode *out)
{
    out->red = (VbeField) {block[at], block[at + 1U]};
    out->green = (VbeField) {block[at + 2U], block[at + 3U]};
    out->blue = (VbeField) {block[at + 4U], block[at + 5U]};
}

void vbe_mode_parse(const uint8_t block[VBE_MODE_BLOCK_SIZE], uint16_t version, uint16_t number,
                    VbeMode *out)
{
    out->number = number;
    out->attributes = read_u16(block, MODE_ATTRIBUTES);
    out->width = read_u16(block, MODE_WIDTH);
    out->height = read_u16(block, MODE_HEIGHT);
    out->bits_per_pixel = block[MODE_BITS];
    out->memory_model = block[MODE_MODEL];
    out->pitch = read_u16(block, MODE_PITCH);
    out->base = read_u32(block, MODE_BASE);
    read_fields(block, MODE_RED, out);

    /* VBE 3.0 says the linear framebuffer's own where it differs from the banked window's. */
    if (version >= VERSION_3 && read_u16(block, MODE_LINEAR_PITCH) != 0) {
        out->pitch = read_u16(block, MODE_LINEAR_PITCH);
        if (block[MODE_LINEAR_RED] != 0) {
            read_fields(block, MODE_LINEAR_RED, out);
        }
    }
}

static bool field_fits(VbeField field)
{
    return field.size != 0 && field.size <= FIELD_BITS_MAX && field.position + field.size <= 32U;
}

static bool usable(const VbeMode *mode, uint32_t width, uint32_t height)
{
    uint16_t wanted = ATTRIBUTE_SUPPORTED | ATTRIBUTE_GRAPHICS | ATTRIBUTE_LINEAR;

    return (mode->attributes & wanted) == wanted && mode->memory_model == MODEL_DIRECT &&
           mode->width == width && mode->height == height && mode->base != 0 &&
           (mode->bits_per_pixel == 32U || mode->bits_per_pixel == 24U ||
            mode->bits_per_pixel == 16U || mode->bits_per_pixel == 15U) &&
           mode->pitch >= width * ((mode->bits_per_pixel + 7U) / 8U) && field_fits(mode->red) &&
           field_fits(mode->green) && field_fits(mode->blue);
}

const VbeMode *vbe_choose(const VbeMode *modes, uint32_t count, uint32_t width, uint32_t height)
{
    const VbeMode *best = NULL;

    for (uint32_t i = 0; i < count; i++) {
        if (usable(&modes[i], width, height) &&
            (best == NULL || modes[i].bits_per_pixel > best->bits_per_pixel)) {
            best = &modes[i];
        }
    }

    return best;
}

static bool listed(const VbeSize *sizes, uint32_t count, uint32_t width, uint32_t height)
{
    for (uint32_t i = 0; i < count; i++) {
        if (sizes[i].width == width && sizes[i].height == height) {
            return true;
        }
    }

    return false;
}

uint32_t vbe_true_color_sizes(const VbeMode *modes, uint32_t count, uint32_t memory, VbeSize *out,
                              uint32_t max)
{
    uint32_t written = 0;

    for (uint32_t i = 0; i < count && written < max; i++) {
        uint32_t width = modes[i].width;
        uint32_t height = modes[i].height;
        const VbeMode *best = vbe_choose(modes, count, width, height);

        if (best == NULL || width < 640U || height < 480U ||
            (best->bits_per_pixel != 24U && best->bits_per_pixel != 32U) ||
            best->pitch * height > memory || listed(out, written, width, height)) {
            continue;
        }
        out[written++] = (VbeSize) {width, height};
    }
    /* Smallest first: a handful of sizes, so an insertion sort. */
    for (uint32_t i = 1; i < written; i++) {
        VbeSize size = out[i];
        uint32_t at = i;

        while (at > 0 && (out[at - 1U].width > size.width || (out[at - 1U].width == size.width &&
                                                              out[at - 1U].height > size.height))) {
            out[at] = out[at - 1U];
            at--;
        }
        out[at] = size;
    }

    return written;
}
