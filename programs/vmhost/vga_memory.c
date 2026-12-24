/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a VGA does with a byte the processor reads or writes while its
 * memory is four planes (ADR-364): in the modes of 16 colours each has a bit
 * of eight pixels, and in those of 256 that programs make themselves each
 * has every fourth pixel. Its documentation tells it: a read fills four
 * latches, and a write mixes the byte, a colour and the latches, for each
 * plane it reaches.
 */
#include "vga_memory.h"

#define ALL_BITS 0xFFU
#define TURN 0x07U
#define FUNCTION_SHIFT 3U
#define READ_PLANE 0x03U

/* The four ways a write goes. */
typedef enum
{
    /* The byte, turned, or a colour in the planes that have it on. */
    WriteByte,
    /* The latches as they are: eight pixels copied at once. */
    WriteLatches,
    /* The byte's low four bits are a colour for all eight pixels. */
    WriteColour,
    /* The colour, where the byte, turned, has its bits. */
    WriteThrough
} write_mode_t;

/* What is done with it and the latches, before the bits that are not to change come from those. */
typedef enum
{
    FunctionReplace,
    FunctionAnd,
    FunctionOr,
    FunctionXor
} function_t;

bool vga_has_planes(const Vga *card)
{
    return !card->large.shown && vga_shows_graphics(card) &&
           (card->sequencer[VGA_SEQUENCER_MEMORY] & VGA_SEQUENCER_CHAINED) == 0 &&
           (card->graphics[VGA_GRAPHICS_MEMORY] & VGA_MEMORY_PLACE) == VGA_MEMORY_AT_A000;
}

bool vga_has_cga(const Vga *card)
{
    return !card->large.shown && vga_shows_graphics(card) &&
           (card->graphics[VGA_GRAPHICS_MEMORY] & VGA_MEMORY_PLACE) == VGA_MEMORY_AT_B800;
}

/* All eight pixels' bits in a plane, for a colour that has the plane's bit or not. */
static uint8_t spread(uint32_t colour, uint32_t plane)
{
    return (colour & (1U << plane)) != 0 ? ALL_BITS : 0U;
}

static uint8_t turned(uint8_t value, uint32_t by)
{
    return (uint8_t) ((value >> by) | (value << (8U - by)));
}

uint8_t vga_read(Vga *card, const uint8_t *memory, uint32_t at)
{
    const uint8_t *graphics = card->graphics;
    uint8_t unlike = 0;

    for (uint32_t plane = 0; plane < VGA_PLANES; plane++) {
        card->latches[plane] = memory[plane * VGA_PLANE_SIZE + at % VGA_PLANE_SIZE];
        if (spread(graphics[VGA_GRAPHICS_CARED], plane) != 0) {
            unlike |= card->latches[plane] ^ spread(graphics[VGA_GRAPHICS_COMPARED], plane);
        }
    }
    if ((graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_READ_COMPARES) != 0) {
        return (uint8_t) ~unlike;
    }

    return card->latches[graphics[VGA_GRAPHICS_READ_PLANE] & READ_PLANE];
}

void vga_write(const Vga *card, uint8_t *memory, uint32_t at, uint8_t value)
{
    const uint8_t *graphics = card->graphics;
    write_mode_t mode = (write_mode_t) (graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_WRITE);
    function_t function = (function_t) (graphics[VGA_GRAPHICS_FUNCTION] >> FUNCTION_SHIFT);
    uint8_t byte = turned(value, graphics[VGA_GRAPHICS_FUNCTION] & TURN);
    uint8_t bits = graphics[VGA_GRAPHICS_BITS];

    if (mode == WriteThrough) {
        bits &= byte;
    }
    for (uint32_t plane = 0; plane < VGA_PLANES; plane++) {
        uint8_t latch = card->latches[plane];
        uint8_t written = byte;

        if (spread(card->sequencer[VGA_SEQUENCER_PLANES], plane) == 0) {
            continue;
        }
        if (mode == WriteColour) {
            written = spread(value, plane);
        } else if (mode == WriteThrough || spread(graphics[VGA_GRAPHICS_COLOURED], plane) != 0) {
            written = spread(graphics[VGA_GRAPHICS_COLOUR], plane);
        }
        if (function == FunctionAnd) {
            written &= latch;
        } else if (function == FunctionOr) {
            written |= latch;
        } else if (function == FunctionXor) {
            written ^= latch;
        }
        if (mode == WriteLatches) {
            written = latch;
        } else {
            written = (uint8_t) ((written & bits) | (latch & ~bits));
        }
        memory[plane * VGA_PLANE_SIZE + at % VGA_PLANE_SIZE] = written;
    }
}

/*
 * The latches are not filled by what the program reads then. One that reads
 * so and only then has the card write them back finds older ones: programs
 * tell the card how to write first (PROVISIONAL).
 */
bool vga_is_plain(const Vga *card, uint32_t *plane_out)
{
    const uint8_t *graphics = card->graphics;
    uint32_t plane = graphics[VGA_GRAPHICS_READ_PLANE] & READ_PLANE;

    *plane_out = plane;

    return (graphics[VGA_GRAPHICS_MODE] & (VGA_GRAPHICS_WRITE | VGA_GRAPHICS_READ_COMPARES)) == 0 &&
           graphics[VGA_GRAPHICS_FUNCTION] == 0 && graphics[VGA_GRAPHICS_BITS] == ALL_BITS &&
           card->sequencer[VGA_SEQUENCER_PLANES] == 1U << plane &&
           spread(graphics[VGA_GRAPHICS_COLOURED], plane) == 0;
}
