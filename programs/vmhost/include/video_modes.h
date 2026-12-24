/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The modes INT 10h 00h sets under DOSHOST: what each gives the card's
 * registers and its colours, as every VGA's BIOS does, and what the BIOS
 * says of it. Portable C.
 */

#ifndef _VMHOST_VIDEO_MODES_H_
#define _VMHOST_VIDEO_MODES_H_

#include <stdbool.h>
#include <stdint.h>

#include "vga.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * What the data area keeps as the mode for any of VESA's, and 00h cannot ask
 * for: 480 lines of 256 colours, with no size of its own (vesa.c has them).
 */
#define VIDEO_MODE_VESA 0xFFU

typedef struct
{
    uint8_t mode;
    bool graphics;
    /* Characters across and down, and a character's lines. */
    uint8_t columns;
    uint8_t rows;
    uint8_t height;
    /* 1Bh's: how many pages, and 200, 350, 400 or 480 lines as 0 to 3. */
    uint8_t pages;
    uint8_t lines;
    /* 00h's answer in AL. */
    uint8_t answer;
    uint16_t colours;
    /* A page's bytes, and the cursor's lines, the first in the high byte. */
    uint16_t page_size;
    uint16_t shape;
} VideoMode;

/** @brief What 00h sets for @p mode, its top bit off; NULL for a mode not built */
const VideoMode *video_mode(uint8_t mode);

/** @brief The card as @p mode has it: its registers, its colours, and no larger picture */
void video_mode_load(const VideoMode *mode, Vga *card);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_MODES_H_ */
