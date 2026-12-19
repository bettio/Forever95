/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DDRAW_FORMAT_H_
#define _DDRAW_FORMAT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * The pixel formats our DirectDraw surfaces take (ADR-482): 8-bit indexes
 * into a palette, 16 bits as 5-5-5 and 5-6-5, 24 and 32 bits. A program
 * names one by a DDPIXELFORMAT, whose words after its size are
 * DdrawPixelWords. Pure, so the host tests it.
 */

/* DDPIXELFORMAT's flags, as ddraw.h names them DDPF_; the DLL asserts they agree. */
#define DDRAW_PIXEL_FOURCC 0x00000004U
#define DDRAW_PIXEL_INDEXED4 0x00000008U
#define DDRAW_PIXEL_INDEXED_TO8 0x00000010U
#define DDRAW_PIXEL_INDEXED8 0x00000020U
#define DDRAW_PIXEL_RGB 0x00000040U
#define DDRAW_PIXEL_INDEXED1 0x00000800U
#define DDRAW_PIXEL_INDEXED2 0x00001000U

/* A DDPIXELFORMAT is 32 bytes, its size first. */
#define DDRAW_PIXEL_FORMAT_SIZE 32U

typedef enum
{
    DdrawFormatNone,
    DdrawFormatPalette8,
    DdrawFormatRgb555,
    DdrawFormatRgb565,
    DdrawFormatRgb24,
    DdrawFormatRgb32
} ddraw_format_t;

/** @brief A DDPIXELFORMAT's words after dwSize, in its order */
typedef struct DdrawPixelWords
{
    uint32_t flags;
    uint32_t fourcc;
    uint32_t bits;
    uint32_t red;
    uint32_t green;
    uint32_t blue;
    uint32_t alpha;
} DdrawPixelWords;

/**
 * @brief The words a format is described by, as DirectDraw hands them out
 */
void ddraw_format_words(ddraw_format_t format, DdrawPixelWords *words);

/**
 * @brief The format a program's description names
 *
 * @return DdrawFormatNone for anything our surfaces cannot hold: a FOURCC,
 * 1, 2 or 4-bit indexes, or masks other than the four we draw
 */
ddraw_format_t ddraw_format_read(const DdrawPixelWords *words);

/** @brief The bytes one pixel takes */
uint32_t ddraw_format_bytes(ddraw_format_t format);

/**
 * @brief The format of a display mode of a depth
 *
 * @return DdrawFormatNone for a depth no mode of ours has
 */
ddraw_format_t ddraw_format_of_depth(uint32_t bits);

/**
 * @brief The format a screen of @p bits holds: 5:5:5 at 16 bits, where the
 *        mode list says 5:6:5 (ddraw_format_of_depth)
 */
ddraw_format_t ddraw_format_of_screen(uint32_t bits);

/**
 * @brief The bits of a pixel that are its colour, those a source key compares
 *
 * @return Every bit of an index, the three masks of a colour, 0 for no format
 */
uint32_t ddraw_format_key_mask(ddraw_format_t format);

#ifdef __cplusplus
}
#endif

#endif /* _DDRAW_FORMAT_H_ */
