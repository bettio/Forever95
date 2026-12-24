/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The picture DOSHOST's card shows, as its registers have it, whoever wrote
 * them: where in the card's memory its pixels are, how large they are on the
 * screen, and what colour each is. A byte a pixel, one after another, is the
 * way of 256 colours, the only one built. Portable C.
 */

#ifndef _VMHOST_PICTURE_H_
#define _VMHOST_PICTURE_H_

#include <stdbool.h>
#include <stdint.h>

#include "vga.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Where a picture comes from. */
typedef enum
{
    /* It is in the card's memory as it is shown. */
    PictureThere,
    /* It is there only once picture_from_planes has made it, or picture_from_cga. */
    PictureOfPlanes,
    PictureOfCga
} picture_kind_t;

/* What a CGA's picture is made of: the 32 KB at B800h. */
#define PICTURE_CGA_SIZE 0x8000U

typedef struct
{
    uint32_t width;
    uint32_t height;
    /* How many of a VGA's dots and lines a pixel takes. */
    uint32_t across;
    uint32_t down;
    /*
     * The first row's place in the card's memory, and how much further each
     * next one is; past @c wrap, a power of two, the memory starts over.
     */
    uint32_t start;
    uint32_t pitch;
    uint32_t wrap;
    /* Whether a window shows none of it: Windows 95 kept VESA's modes to the whole screen (D3). */
    bool whole_only;
    picture_kind_t kind;
} Picture;

/** @brief The picture @p card shows; false for text, and for pixels kept in a way not built */
bool picture_shape(const Vga *card, Picture *picture_out);

/** @brief Make @p picture, a byte a pixel, of the planes in the card's @p memory */
void picture_from_planes(const Vga *card, uint8_t *memory, const Picture *picture);

/** @brief The same of a CGA's pixels, two bits or one each, in the PICTURE_CGA_SIZE bytes @p cga */
void picture_from_cga(const Vga *card, const uint8_t *cga, uint8_t *memory, const Picture *picture);

/** @brief What each byte of it is on the screen, 00RRGGBB, VGA_COLOURS of them */
void picture_colours(const Vga *card, uint32_t *colours_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_PICTURE_H_ */
