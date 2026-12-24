/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Text in the graphics modes under DOSHOST: the BIOS's letters, drawn as
 * pixels in whatever way a mode keeps them. Portable C over the CPU interface.
 */

#ifndef _VMHOST_VIDEO_GLYPHS_H_
#define _VMHOST_VIDEO_GLYPHS_H_

#include <stdbool.h>
#include <stdint.h>

#include "cpu.h"
#include "video.h"

#ifdef __cplusplus
extern "C" {
#endif

/* The interrupts whose vectors are no code, but where the letters are: all of them, and a CGA's second half. */
#define GLYPHS_VECTOR 0x43U
#define GLYPHS_VECTOR_CGA 0x1FU

/* The video ROM's tables: a letter's lines one after another, its first dot the highest bit. */
#define GLYPHS_ROM_SEGMENT 0xC000U
#define GLYPHS_ROM_8 0x0100U
#define GLYPHS_ROM_8_CGA (GLYPHS_ROM_8 + 0x80U * 8U)
#define GLYPHS_ROM_14 (GLYPHS_ROM_8 + 0x100U * 8U)
#define GLYPHS_ROM_16 (GLYPHS_ROM_14 + 0x100U * 14U)
/* What a cell of nine dots shows otherwise: nothing, a table that ends at once. */
#define GLYPHS_ROM_NINE (GLYPHS_ROM_16 + 0x100U * 16U)

/** @brief A page of text over a graphics mode's pixels */
typedef struct
{
    Video *video;
    Vm *vm;
    /* The BIOS's mode, and the page's first byte as it counts them. */
    uint8_t mode;
    uint32_t start;
    /* Letters across, and a letter's lines. */
    uint16_t columns;
    uint16_t height;
} GlyphPage;

/** @brief Rows and columns of letters, the last ones of it too */
typedef struct
{
    uint32_t top;
    uint32_t left;
    uint32_t bottom;
    uint32_t right;
} GlyphArea;

/** @brief Where the ROM has its letters of @p height lines, 8, 14 or 16; 16's for any other */
uint16_t glyphs_rom(uint32_t height);

/** @brief The vector @p vector, one of the two above, at @p segment and @p offset */
void glyphs_point(Vm *vm, uint32_t vector, uint16_t segment, uint16_t offset);

/** @brief Where it is */
void glyphs_pointed(Vm *vm, uint32_t vector, uint16_t *segment_out, uint16_t *offset_out);

/** @brief The letter @p c in @p colour on 0; with its bit 7, in 16 colours or fewer, only turned by it */
void glyphs_draw(const GlyphPage *page, uint32_t row, uint32_t column, uint8_t c, uint8_t colour);

/** @brief Which letter's dots are there, whatever their colours; 0 for none */
uint8_t glyphs_read(const GlyphPage *page, uint32_t row, uint32_t column);

/** @brief @p area moved by @p rows rows, 1 to all it has, and those it leaves filled with @p colour */
void glyphs_scroll(const GlyphPage *page, const GlyphArea *area, uint32_t rows, uint8_t colour,
                   bool up);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VIDEO_GLYPHS_H_ */
