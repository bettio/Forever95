/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A picture from the card's registers (ADR-360). They tell all of it: a
 * program sets a mode by the BIOS and then changes some, for other sizes or
 * to move the picture over its memory, and no call says so. Only VESA's
 * larger ones are told by calls alone (ADR-361).
 */
#include "picture.h"

/* The dots of a character's column. */
#define COLUMN_DOTS 8U

/* The CRTC counts four pixels of 256 colours as one, and a row's length in two of those. */
#define START_PIXELS 4U
#define PITCH_PIXELS 8U
/* What a segment reaches, and so all there is of a VGA's picture of pixels one after another. */
#define CHAINED_MEMORY 0x10000U

/* The CRTC's height register: a row's last line, and each line shown twice. */
#define HEIGHT_MASK 0x1FU
#define HEIGHT_TWICE 0x80U

/* A colour's six bits as eight, 63 being 255. */
#define SIX_TO_EIGHT(value) (((uint32_t) (value) << 2) | ((uint32_t) (value) >> 4))

bool picture_shape(const Vga *card, Picture *picture_out)
{
    uint32_t dots = (card->crtc[VGA_CRTC_COLUMNS] + 1U) * COLUMN_DOTS;
    uint8_t height = card->crtc[VGA_CRTC_HEIGHT];

    if (card->large.shown) {
        picture_out->width = card->large.width;
        picture_out->height = card->large.height;
        picture_out->across = 1;
        picture_out->down = 1;
        picture_out->start = card->large.start;
        picture_out->pitch = card->large.pitch;
        picture_out->wrap = VGA_CARD_MEMORY;
        picture_out->whole_only = true;
        return true;
    }
    if (!vga_shows_graphics(card) ||
        (card->graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_256) == 0 ||
        (card->sequencer[VGA_SEQUENCER_MEMORY] & VGA_SEQUENCER_CHAINED) == 0) {
        return false;
    }
    picture_out->across = 1;
    if ((card->attribute[VGA_ATTRIBUTE_MODE] & VGA_MODE_TWO_DOTS) != 0) {
        picture_out->across = 2;
    }
    picture_out->width = dots / picture_out->across;
    picture_out->down = (height & HEIGHT_MASK) + 1U;
    if ((height & HEIGHT_TWICE) != 0) {
        picture_out->down *= 2U;
    }
    picture_out->height = vga_lines(card) / picture_out->down;
    picture_out->start = (((uint32_t) card->crtc[VGA_CRTC_START_HIGH] << 8) |
                          card->crtc[VGA_CRTC_START_LOW]) *
                         START_PIXELS;
    picture_out->pitch = card->crtc[VGA_CRTC_PITCH] * PITCH_PIXELS;
    picture_out->wrap = CHAINED_MEMORY;
    picture_out->whole_only = false;

    return picture_out->height != 0;
}

/* Black all over while the card is told to show nothing, which a program does as it draws. */
void picture_colours(const Vga *card, uint32_t *colours_out)
{
    bool shown = vga_shows_anything(card);

    for (uint32_t pixel = 0; pixel < VGA_COLOURS; pixel++) {
        const VgaColour *colour = &card->colours[pixel & card->colour_mask];

        colours_out[pixel] = shown ? (SIX_TO_EIGHT(colour->red) << 16) |
                                         (SIX_TO_EIGHT(colour->green) << 8) |
                                         SIX_TO_EIGHT(colour->blue)
                                   : 0U;
    }
}
