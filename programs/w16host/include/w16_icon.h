/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Icons and cursors from a 16-bit module's resources (ADR-283): which of a
 * group's pictures to draw, and a picture's parts as CreateIconIndirect
 * takes them. A picture is a DIB of twice its height, its colours (the XOR
 * image) then its AND plane, bottom row first; a cursor's starts with its
 * hot spot. Pure.
 */
#ifndef _W16HOST_W16_ICON_H_
#define _W16HOST_W16_ICON_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* The largest picture drawn: 64 pixels a side. */
#define W16_ICON_SIDE_MAX 64U
/* Its planes for CreateBitmap: the AND plane over the XOR plane, rows of words. */
#define W16_ICON_PLANES_MAX (W16_ICON_SIDE_MAX / 8U * 2U * W16_ICON_SIDE_MAX)
/* Its DIB header and colours, at most 256 of them. */
#define W16_ICON_INFO_MAX (40U + 256U * 4U)

typedef struct
{
    const uint8_t *dib;
    uint32_t width;
    /* The picture's, half its DIB's. */
    uint32_t height;
    uint32_t bits;
    /* The header with its colours, where the XOR image starts. */
    uint32_t info_size;
    uint32_t xor_stride;
    uint32_t and_offset;
    uint32_t and_stride;
    uint16_t hot_x;
    uint16_t hot_y;
} W16IconPicture;

/*
 * The picture of a group to draw: one 32 pixels a side if the group has
 * one, of the most bits a pixel (PROVISIONAL: Windows 95 picks by the
 * screen's depth); else the first. Its id, false for an empty group.
 */
bool w16_icon_choose(const uint8_t *group, uint32_t length, bool cursor, uint16_t *id_out);

/* A picture's resource as its parts: false for one this host does not draw. */
bool w16_icon_picture(const uint8_t *resource, uint32_t length, bool cursor, W16IconPicture *out);

/*
 * Its AND plane, with @p with_xor its one-bit XOR image below it, as
 * CreateBitmap's monochrome rows: top row first, each a whole number of
 * words. A one-bit picture's two colours are taken as black and white
 * (PROVISIONAL). The bytes written; 0 when @p size is too small.
 */
uint32_t w16_icon_planes(const W16IconPicture *picture, bool with_xor, uint8_t *out, uint32_t size);

/* Its DIB header and colours for the XOR image alone: its height halved. The bytes written. */
uint32_t w16_icon_info(const W16IconPicture *picture, uint8_t *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _W16HOST_W16_ICON_H_ */
