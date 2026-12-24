/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The VGA's modes (ADR-359). A mode's registers are the ones IBM's BIOS gave
 * it, which every VGA's has: programs change some of them and count on the
 * rest. Its colours are made by the rules behind them. Both were compared
 * with the BIOS of the VGA Windows 95 was measured on, byte by byte.
 */
#include "video_modes.h"

#include <stddef.h>

typedef struct
{
    uint8_t misc;
    uint8_t sequencer[VGA_SEQUENCER_REGISTERS];
    uint8_t crtc[VGA_CRTC_REGISTERS];
    uint8_t graphics[VGA_GRAPHICS_REGISTERS];
    uint8_t attribute[VGA_ATTRIBUTE_REGISTERS];
} ModeRegisters;

/* The colours a mode starts with. */
typedef enum
{
    /* The 64 of the EGA, six bits of a colour number, two for each of red, green and blue. */
    ColoursEga,
    /* 256: the 16 of text, 16 greys, nine rings of 24 hues and 8 of black. */
    ColoursVga
} mode_colours_t;

typedef struct
{
    VideoMode mode;
    mode_colours_t colours;
    ModeRegisters registers;
} ModeRow;

static const ModeRow modes[] = {
    /* 00h and 01h, text of 40 columns: 400 lines, cells of 16. */
    {{0x00, false, 40, 25, 16, 8, 2, 0x30, 16, 0x0800, 0x0607},
     ColoursEga,
     {0x67,
      {0x03, 0x08, 0x03, 0x00, 0x02},
      {0x2D, 0x27, 0x28, 0x90, 0x2B, 0xA0, 0xBF, 0x1F, 0x00, 0x4F, 0x0D, 0x0E, 0x00,
       0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x14, 0x1F, 0x96, 0xB9, 0xA3, 0xFF},
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0E, 0x0F, 0xFF},
      {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07, 0x38, 0x39, 0x3A,
       0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x0C, 0x00, 0x0F, 0x08, 0x00}}},
    /* 02h and 03h, of 80. */
    {{0x02, false, 80, 25, 16, 8, 2, 0x30, 16, 0x1000, 0x0607},
     ColoursEga,
     {0x67,
      {0x03, 0x00, 0x03, 0x00, 0x02},
      {0x5F, 0x4F, 0x50, 0x82, 0x55, 0x81, 0xBF, 0x1F, 0x00, 0x4F, 0x0D, 0x0E, 0x00,
       0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x28, 0x1F, 0x96, 0xB9, 0xA3, 0xFF},
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x10, 0x0E, 0x0F, 0xFF},
      {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x14, 0x07, 0x38, 0x39, 0x3A,
       0x3B, 0x3C, 0x3D, 0x3E, 0x3F, 0x0C, 0x00, 0x0F, 0x08, 0x00}}},
    /* 13h, 320x200 in 256 colours. */
    {{0x13, true, 40, 25, 8, 1, 0, 0x20, 256, 0x2000, 0x0000},
     ColoursVga,
     {0x63,
      {0x03, 0x01, 0x0F, 0x00, 0x0E},
      {0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0xBF, 0x1F, 0x00, 0x41, 0x00, 0x00, 0x00,
       0x00, 0x00, 0x00, 0x9C, 0x8E, 0x8F, 0x28, 0x40, 0x96, 0xB9, 0xA3, 0xFF},
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0F, 0xFF},
      {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
       0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x41, 0x00, 0x0F, 0x00, 0x00}}},
    /* VESA's: what a VGA shows 480 lines with, 60 times a second, and 13h's way with pixels. */
    {{VIDEO_MODE_VESA, true, 80, 30, 16, 1, 3, 0x20, 256, 0xA000, 0x0000},
     ColoursVga,
     {0xE3,
      {0x03, 0x01, 0x0F, 0x00, 0x0E},
      {0x5F, 0x4F, 0x50, 0x82, 0x54, 0x80, 0x0B, 0x3E, 0x00, 0x40, 0x00, 0x00, 0x00,
       0x00, 0x00, 0x00, 0xEA, 0x8C, 0xDF, 0x50, 0x00, 0xE7, 0x04, 0xA3, 0xFF},
      {0x00, 0x00, 0x00, 0x00, 0x00, 0x40, 0x05, 0x0F, 0xFF},
      {0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A,
       0x0B, 0x0C, 0x0D, 0x0E, 0x0F, 0x01, 0x00, 0x0F, 0x00, 0x00}}},
};

/* 00h to 03h are two shapes of text, the odd ones in colour where a card had both. */
#define LAST_TEXT 0x03U

static const ModeRow *row_of(uint8_t mode)
{
    uint8_t shape = mode <= LAST_TEXT ? (uint8_t) (mode & ~1U) : mode;

    for (uint32_t row = 0; row < sizeof(modes) / sizeof(modes[0]); row++) {
        if (modes[row].mode.mode == shape) {
            return &modes[row];
        }
    }

    return NULL;
}

const VideoMode *video_mode(uint8_t mode)
{
    const ModeRow *row = row_of(mode);

    return row == NULL ? NULL : &row->mode;
}

/* A component of six bits, made of two thirds of it and of a third. */
#define TWO_THIRDS 0x2AU
#define THIRD 0x15U

static uint8_t component(uint32_t number, uint32_t two_thirds, uint32_t third)
{
    return (uint8_t) (((number & two_thirds) != 0 ? TWO_THIRDS : 0U) +
                      ((number & third) != 0 ? THIRD : 0U));
}

/* One of the EGA's 64: bits 2, 1 and 0 are two thirds of red, green and blue, 5, 4 and 3 thirds. */
static VgaColour ega_colour(uint32_t number)
{
    return (VgaColour) {component(number, 0x04U, 0x20U), component(number, 0x02U, 0x10U),
                        component(number, 0x01U, 0x08U)};
}

/* One of text's 16 among those 64: bit 3 is a third of all three; 6 is brown, not dark yellow. */
static VgaColour text_colour(uint32_t number)
{
    return ega_colour(number == 6U ? 0x14U : (number & 7U) | ((number & 8U) != 0 ? 0x38U : 0U));
}

#define TEXT_COLOURS 16U
#define GREYS 16U
#define RINGS 9U
#define HUES 24U
#define RING_LEVELS 5U

static const uint8_t greys[GREYS] = {0x00, 0x05, 0x08, 0x0B, 0x0E, 0x11, 0x14, 0x18,
                                     0x1C, 0x20, 0x24, 0x28, 0x2D, 0x32, 0x38, 0x3F};

/* A ring's levels of a component: in full, half and quarter light, each strong, pale and paler. */
static const uint8_t ring_levels[RINGS][RING_LEVELS] = {
    {0x00, 0x10, 0x1F, 0x2F, 0x3F}, {0x1F, 0x27, 0x2F, 0x37, 0x3F},
    {0x2D, 0x31, 0x36, 0x3A, 0x3F}, {0x00, 0x07, 0x0E, 0x15, 0x1C},
    {0x0E, 0x11, 0x15, 0x18, 0x1C}, {0x14, 0x16, 0x18, 0x1A, 0x1C},
    {0x00, 0x04, 0x08, 0x0C, 0x10}, {0x08, 0x0A, 0x0C, 0x0E, 0x10},
    {0x0B, 0x0C, 0x0D, 0x0F, 0x10},
};

/* How much of a component a hue has: four steps up, eight at the top, four down, eight without. */
static uint32_t ramp(uint32_t hue)
{
    uint32_t step = hue % HUES;

    if (step < 4U) {
        return step;
    }
    if (step <= 12U) {
        return 4U;
    }

    return step < 16U ? 16U - step : 0U;
}

/* The rings start at blue and go by magenta, red, yellow, green and cyan. */
static VgaColour ring_colour(uint32_t ring, uint32_t hue)
{
    const uint8_t *levels = ring_levels[ring];

    return (VgaColour) {levels[ramp(hue)], levels[ramp(hue + 16U)], levels[ramp(hue + 8U)]};
}

static VgaColour vga_colour(uint32_t number)
{
    if (number < TEXT_COLOURS) {
        return text_colour(number);
    }
    number -= TEXT_COLOURS;
    if (number < GREYS) {
        return (VgaColour) {greys[number], greys[number], greys[number]};
    }
    number -= GREYS;
    if (number < RINGS * HUES) {
        return ring_colour(number / HUES, number % HUES);
    }

    return (VgaColour) {0, 0, 0};
}

#define EGA_COLOURS 64U

void video_mode_load(const VideoMode *mode, Vga *card)
{
    const ModeRow *row = row_of(mode->mode);
    const ModeRegisters *registers = &row->registers;

    card->misc = registers->misc;
    for (uint32_t index = 0; index < VGA_SEQUENCER_REGISTERS; index++) {
        card->sequencer[index] = registers->sequencer[index];
    }
    for (uint32_t index = 0; index < VGA_CRTC_REGISTERS; index++) {
        card->crtc[index] = registers->crtc[index];
    }
    for (uint32_t index = 0; index < VGA_GRAPHICS_REGISTERS; index++) {
        card->graphics[index] = registers->graphics[index];
    }
    for (uint32_t index = 0; index < VGA_ATTRIBUTE_REGISTERS; index++) {
        card->attribute[index] = registers->attribute[index];
    }
    /* The BIOS turns the screen on last, by the register's index. */
    card->attribute_index = VGA_ATTRIBUTE_SHOWN;
    card->attribute_data = false;
    card->large.shown = false;
    card->colour_mask = 0xFFU;
    for (uint32_t number = 0; number < VGA_COLOURS; number++) {
        if (row->colours == ColoursVga) {
            card->colours[number] = vga_colour(number);
        } else {
            card->colours[number] =
                number < EGA_COLOURS ? ega_colour(number) : (VgaColour) {0, 0, 0};
        }
    }
}
