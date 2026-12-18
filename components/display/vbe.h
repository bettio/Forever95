/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VBE_H_
#define _VBE_H_

#include <stdbool.h>
#include <stdint.h>

/* What VBE's calls fill: its information (4F00h) and a mode's (4F01h). */
#define VBE_INFO_BLOCK_SIZE 512U
#define VBE_MODE_BLOCK_SIZE 256U
#define VBE_MODES_MAX 128U

/* A colour's bits in a pixel: how many, and the lowest's place. */
typedef struct
{
    uint8_t size;
    uint8_t position;
} VbeField;

typedef struct
{
    /* BCD: 0x0300 for 3.0. */
    uint16_t version;
    /* The mode list's real-mode address, segment in the high half. */
    uint32_t modes;
    uint32_t memory_kib;
} VbeInfo;

typedef struct
{
    uint16_t number;
    uint16_t attributes;
    uint32_t width;
    uint32_t height;
    uint32_t bits_per_pixel;
    uint32_t memory_model;
    /* Bytes from one row's start to the next's, in the linear framebuffer. */
    uint32_t pitch;
    /* The linear framebuffer's physical address. */
    uint32_t base;
    VbeField red;
    VbeField green;
    VbeField blue;
} VbeMode;

/**
 * @brief VBE's information block as 4F00h filled it: "VESA" and its version
 */
bool vbe_info_parse(const uint8_t block[VBE_INFO_BLOCK_SIZE], VbeInfo *out);

/**
 * @brief A mode's information block as 4F01h filled it
 *
 * From VBE 3.0 the linear framebuffer's own pitch and fields, where given.
 */
void vbe_mode_parse(const uint8_t block[VBE_MODE_BLOCK_SIZE], uint16_t version, uint16_t number,
                    VbeMode *out);

/**
 * @brief The mode to set for a desktop of a size
 *
 * Supported, graphics, with a linear framebuffer, direct colour of fields of
 * at most 8 bits: the deepest of 32, 24, 16 and 15 bits, exactly that size.
 *
 * @return The mode, or NULL when none will do
 */
const VbeMode *vbe_choose(const VbeMode *modes, uint32_t count, uint32_t width, uint32_t height);

typedef struct
{
    uint32_t width;
    uint32_t height;
} VbeSize;

/**
 * @brief The sizes a desktop can be shown at in True Color (ADR-404)
 *
 * Each size once whose deepest usable mode (vbe_choose's) is 24 or 32 bits,
 * at least 640x480, its framebuffer within @p memory bytes; smallest first,
 * by width and then height. Answers how many it wrote, at most @p max.
 */
uint32_t vbe_true_color_sizes(const VbeMode *modes, uint32_t count, uint32_t memory, VbeSize *out,
                              uint32_t max);

#endif /* _VBE_H_ */
