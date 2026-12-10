/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "w16_icon.h"

#define GROUP_HEADER 6U
#define GROUP_ENTRY 14U
#define HOT_SPOT_BYTES 4U
#define INFO_HEADER 40U
#define CHOSEN_SIDE 32U

static uint32_t get16(const uint8_t *at)
{
    return (uint32_t) at[0] | (uint32_t) at[1] << 8;
}

static uint32_t get32(const uint8_t *at)
{
    return get16(at) | get16(at + 2) << 16;
}

static void put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t) value;
    at[1] = (uint8_t) (value >> 8);
    at[2] = (uint8_t) (value >> 16);
    at[3] = (uint8_t) (value >> 24);
}

/* A group entry's bits a pixel: an icon's from its colour count when it gives none. */
static uint32_t entry_bits(const uint8_t *entry, bool cursor)
{
    uint32_t bits = get16(entry + 6);
    uint32_t colors = entry[2];

    if (bits != 0 || cursor) {
        return bits;
    }

    return colors == 2U ? 1U : colors == 16U ? 4U : 8U;
}

bool w16_icon_choose(const uint8_t *group, uint32_t length, bool cursor, uint16_t *id_out)
{
    uint32_t count = length >= GROUP_HEADER ? get16(group + 4) : 0;
    bool found = false;
    bool found_sized = false;
    uint32_t found_bits = 0;

    for (uint32_t index = 0; index < count; index++) {
        const uint8_t *entry = group + GROUP_HEADER + index * GROUP_ENTRY;

        if (GROUP_HEADER + (index + 1U) * GROUP_ENTRY > length) {
            break;
        }

        /* An icon's sides are bytes; a cursor's are words, its height twice its picture's. */
        uint32_t width = cursor ? get16(entry) : entry[0];
        uint32_t height = cursor ? get16(entry + 2) / 2U : entry[1];
        bool sized = width == CHOSEN_SIDE && height == CHOSEN_SIDE;
        uint32_t bits = entry_bits(entry, cursor);

        if (!found || (sized && !found_sized) || (sized == found_sized && bits > found_bits)) {
            found = true;
            found_sized = sized;
            found_bits = bits;
            *id_out = (uint16_t) get16(entry + 12);
        }
    }

    return found;
}

bool w16_icon_picture(const uint8_t *resource, uint32_t length, bool cursor, W16IconPicture *out)
{
    uint32_t at = cursor ? HOT_SPOT_BYTES : 0U;

    if (length < at + INFO_HEADER) {
        return false;
    }

    const uint8_t *dib = resource + at;
    uint32_t header = get32(dib);
    uint32_t width = get32(dib + 4);
    int32_t doubled = (int32_t) get32(dib + 8);
    uint32_t bits = get16(dib + 14);
    uint32_t used = get32(dib + 32);

    if (header < INFO_HEADER || get32(dib + 16) != 0 || width == 0 || width > W16_ICON_SIDE_MAX ||
        doubled <= 0 || (doubled & 1) != 0 || (uint32_t) doubled / 2U > W16_ICON_SIDE_MAX ||
        (bits != 1U && bits != 4U && bits != 8U && bits != 24U && bits != 32U) ||
        (bits <= 8U && used > (1U << bits))) {
        return false;
    }

    uint32_t height = (uint32_t) doubled / 2U;
    uint32_t colors = bits <= 8U ? (used != 0 ? used : 1U << bits) : 0U;

    out->dib = dib;
    out->width = width;
    out->height = height;
    out->bits = bits;
    out->info_size = header + colors * 4U;
    out->xor_stride = (width * bits + 31U) / 32U * 4U;
    out->and_offset = out->info_size + out->xor_stride * height;
    out->and_stride = (width + 31U) / 32U * 4U;
    out->hot_x = (uint16_t) (cursor ? get16(resource) : width / 2U);
    out->hot_y = (uint16_t) (cursor ? get16(resource + 2) : height / 2U);

    return at + out->and_offset + out->and_stride * height <= length;
}

uint32_t w16_icon_planes(const W16IconPicture *picture, bool with_xor, uint8_t *out, uint32_t size)
{
    uint32_t stride = (picture->width + 15U) / 16U * 2U;
    uint32_t rows = with_xor ? picture->height * 2U : picture->height;

    if (stride * rows > size || (with_xor && picture->bits != 1U)) {
        return 0;
    }
    for (uint32_t y = 0; y < picture->height; y++) {
        /* A DIB keeps its bottom row first; CreateBitmap takes the top first. */
        uint32_t row = picture->height - 1U - y;

        for (uint32_t byte = 0; byte < stride; byte++) {
            out[y * stride + byte] =
                picture->dib[picture->and_offset + row * picture->and_stride + byte];
            if (with_xor) {
                out[(picture->height + y) * stride + byte] =
                    picture->dib[picture->info_size + row * picture->xor_stride + byte];
            }
        }
    }

    return stride * rows;
}

uint32_t w16_icon_info(const W16IconPicture *picture, uint8_t *out, uint32_t size)
{
    if (picture->info_size > size) {
        return 0;
    }
    for (uint32_t at = 0; at < picture->info_size; at++) {
        out[at] = picture->dib[at];
    }
    put32(out + 8, picture->height);
    put32(out + 20, 0);

    return picture->info_size;
}
