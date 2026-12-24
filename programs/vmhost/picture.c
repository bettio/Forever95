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

#include "vga_memory.h"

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

/* The picture made of the planes: after them in the card's memory, and no larger than this. */
#define MADE_AT (VGA_PLANES * VGA_PLANE_SIZE)
#define MADE_MAX 0xB0000U
#define DOTS_MAX 2048U

/* A place in the four planes is eight pixels of 16 colours, or four of 256. */
#define PIXELS_16 8U
#define PIXELS_256 4U
#define PAN_MASK 0x07U
#define PIXEL_16_MASK 0x0FU
#define COLOUR_64_MASK 0x3FU
#define PAGE_HIGH 0x0CU
#define PAGE_LOW 0x03U

/* Eight pixels, as bytes and as words. */
typedef union
{
    uint8_t pixels[PIXELS_16];
    uint32_t words[2];
} Eight;

static bool pixels_of_256(const Vga *card)
{
    return (card->graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_256) != 0;
}

bool picture_shape(const Vga *card, Picture *picture_out)
{
    uint32_t dots = (card->crtc[VGA_CRTC_COLUMNS] + 1U) * COLUMN_DOTS;
    uint8_t height = card->crtc[VGA_CRTC_HEIGHT];
    picture_kind_t kind = PictureThere;

    if (vga_has_planes(card)) {
        kind = PictureOfPlanes;
    } else if (vga_has_cga(card)) {
        kind = PictureOfCga;
    }
    picture_out->kind = kind;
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
    if (kind == PictureThere &&
        (!vga_shows_graphics(card) || !pixels_of_256(card) ||
         (card->sequencer[VGA_SEQUENCER_MEMORY] & VGA_SEQUENCER_CHAINED) == 0)) {
        return false;
    }
    picture_out->across = 1;
    if ((card->attribute[VGA_ATTRIBUTE_MODE] & VGA_MODE_TWO_DOTS) != 0) {
        picture_out->across = 2;
    }
    picture_out->width = dots / picture_out->across;
    if ((card->sequencer[VGA_SEQUENCER_CLOCK] & VGA_CLOCK_HALVED) != 0) {
        picture_out->across *= 2U;
    }
    /* A CGA's lines are each a row of their own. */
    picture_out->down = kind == PictureOfCga ? 1U : (height & HEIGHT_MASK) + 1U;
    if ((height & HEIGHT_TWICE) != 0) {
        picture_out->down *= 2U;
    }
    picture_out->height = vga_lines(card) / picture_out->down;
    picture_out->whole_only = false;
    if (kind != PictureThere) {
        picture_out->start = MADE_AT;
        picture_out->pitch = picture_out->width;
        picture_out->wrap = VGA_CARD_MEMORY;
        return picture_out->height != 0 &&
               picture_out->width * picture_out->height <= MADE_MAX;
    }
    picture_out->start = (((uint32_t) card->crtc[VGA_CRTC_START_HIGH] << 8) |
                          card->crtc[VGA_CRTC_START_LOW]) *
                         START_PIXELS;
    picture_out->pitch = card->crtc[VGA_CRTC_PITCH] * PITCH_PIXELS;
    picture_out->wrap = CHAINED_MEMORY;

    return picture_out->height != 0;
}

/* Each byte's eight bits as eight bytes, the highest first: the leftmost pixel's. */
static const Eight *eights(void)
{
    static Eight all[0x100U];

    if (all[1].pixels[PIXELS_16 - 1U] == 0) {
        for (uint32_t byte = 0; byte < 0x100U; byte++) {
            for (uint32_t pixel = 0; pixel < PIXELS_16; pixel++) {
                all[byte].pixels[pixel] = (uint8_t) ((byte >> (PIXELS_16 - 1U - pixel)) & 1U);
            }
        }
    }

    return all;
}

/* @p count places of a row from @p at on, each @p unit further, into @p out. */
static void row_of_16(const uint8_t *memory, uint32_t at, uint32_t unit, uint32_t count, Eight *out)
{
    const Eight *all = eights();

    for (; count != 0; count--, out++, at = (at + unit) % VGA_PLANE_SIZE) {
        const Eight *first = &all[memory[at]];
        const Eight *second = &all[memory[VGA_PLANE_SIZE + at]];
        const Eight *third = &all[memory[2U * VGA_PLANE_SIZE + at]];
        const Eight *fourth = &all[memory[3U * VGA_PLANE_SIZE + at]];

        for (uint32_t half = 0; half < 2U; half++) {
            out->words[half] = first->words[half] | (second->words[half] << 1) |
                               (third->words[half] << 2) | (fourth->words[half] << 3);
        }
    }
}

static void row_of_256(const uint8_t *memory, uint32_t at, uint32_t unit, uint32_t count,
                       uint8_t *out)
{
    for (; count != 0; count--, out += PIXELS_256, at = (at + unit) % VGA_PLANE_SIZE) {
        for (uint32_t plane = 0; plane < VGA_PLANES; plane++) {
            out[plane] = memory[plane * VGA_PLANE_SIZE + at];
        }
    }
}

/* How many bytes further each place that the CRTC counts is. */
static uint32_t place_size(const Vga *card)
{
    if ((card->crtc[VGA_CRTC_UNDERLINE] & VGA_UNDERLINE_BY_FOUR) != 0) {
        return 4;
    }

    return (card->crtc[VGA_CRTC_MODE] & VGA_CRTC_MODE_BY_ONE) != 0 ? 1U : 2U;
}

/*
 * The rows from the start the CRTC has, and from the memory's beginning past
 * the line it compares with, which is how a game keeps its status line still
 * while the rest scrolls. A row starts some pixels into its first place, for
 * a picture that scrolls by less than one.
 */
void picture_from_planes(const Vga *card, uint8_t *memory, const Picture *picture)
{
    static Eight row[DOTS_MAX / PIXELS_16 + 1U];
    bool of_256 = pixels_of_256(card);
    uint32_t each = of_256 ? PIXELS_256 : PIXELS_16;
    uint32_t count = picture->width / each;
    uint32_t pan = card->attribute[VGA_ATTRIBUTE_PAN] & PAN_MASK;
    uint32_t compare = card->crtc[VGA_CRTC_COMPARE];
    uint32_t unit = place_size(card);
    uint8_t *out = &memory[picture->start];
    bool split = false;

    if ((card->crtc[VGA_CRTC_OVERFLOW] & VGA_OVERFLOW_COMPARE) != 0) {
        compare |= 0x100U;
    }
    if ((card->crtc[VGA_CRTC_HEIGHT] & VGA_HEIGHT_COMPARE) != 0) {
        compare |= 0x200U;
    }
    if (of_256) {
        pan /= 2U;
    }

    uint32_t at = (((uint32_t) card->crtc[VGA_CRTC_START_HIGH] << 8) |
                   card->crtc[VGA_CRTC_START_LOW]) *
                  unit;

    for (uint32_t line = 0; line < picture->height; line++, out += picture->pitch) {
        if (!split && line * picture->down > compare) {
            split = true;
            at = 0;
            if ((card->attribute[VGA_ATTRIBUTE_MODE] & VGA_MODE_SPLIT_STAYS) != 0) {
                pan = 0;
            }
        }
        if (of_256) {
            row_of_256(memory, at % VGA_PLANE_SIZE, unit, count + 1U, (uint8_t *) row);
        } else {
            row_of_16(memory, at % VGA_PLANE_SIZE, unit, count + 1U, row);
        }
        for (uint32_t pixel = 0; pixel < picture->width; pixel++) {
            out[pixel] = ((const uint8_t *) row)[pan + pixel];
        }
        at += card->crtc[VGA_CRTC_PITCH] * 2U * unit;
    }
}

/* A CGA's odd rows, and where they are when the CRTC finds them by their line's lowest bit. */
#define CGA_ODD_ROWS 0x2000U

void picture_from_cga(const Vga *card, const uint8_t *cga, uint8_t *memory, const Picture *picture)
{
    uint32_t bits = (card->graphics[VGA_GRAPHICS_MODE] & VGA_GRAPHICS_TWO_BITS) != 0 ? 2U : 1U;
    uint32_t lines = (card->crtc[VGA_CRTC_HEIGHT] & HEIGHT_MASK) + 1U;
    uint32_t unit = place_size(card);
    uint32_t start = (((uint32_t) card->crtc[VGA_CRTC_START_HIGH] << 8) |
                      card->crtc[VGA_CRTC_START_LOW]) *
                     unit;
    uint8_t *out = &memory[picture->start];

    for (uint32_t row = 0; row < picture->height; row++, out += picture->pitch) {
        uint32_t line = row % lines;
        uint32_t at = start + row / lines * card->crtc[VGA_CRTC_PITCH] * 2U * unit;

        if ((card->crtc[VGA_CRTC_MODE] & VGA_CRTC_MODE_WHOLE) == 0) {
            at = (at & ~CGA_ODD_ROWS) | ((line & 1U) != 0 ? CGA_ODD_ROWS : 0U);
        }
        for (uint32_t pixel = 0; pixel < picture->width; pixel++) {
            uint32_t bit = pixel * bits;
            uint8_t byte = cga[(at + bit / 8U) % PICTURE_CGA_SIZE];

            out[pixel] = (uint8_t) ((byte >> (8U - bits - bit % 8U)) & ((1U << bits) - 1U));
        }
    }
}

/* Which of the DAC's colours @p pixel is: one of 16 goes through the attribute controller's. */
static uint32_t colour_number(const Vga *card, uint32_t pixel)
{
    if (card->large.shown || pixels_of_256(card)) {
        return pixel;
    }

    uint32_t page = card->attribute[VGA_ATTRIBUTE_PAGE];
    uint32_t seen = pixel & card->attribute[VGA_ATTRIBUTE_PLANES] & PIXEL_16_MASK;
    uint32_t number = card->attribute[seen] & COLOUR_64_MASK;

    if ((card->attribute[VGA_ATTRIBUTE_MODE] & VGA_MODE_PAGES_OF_16) != 0) {
        number = (number & PIXEL_16_MASK) | ((page & PAGE_LOW) << 4);
    }

    return number | ((page & PAGE_HIGH) << 4);
}

/* Black all over while the card is told to show nothing, which a program does as it draws. */
void picture_colours(const Vga *card, uint32_t *colours_out)
{
    bool shown = vga_shows_anything(card);

    for (uint32_t pixel = 0; pixel < VGA_COLOURS; pixel++) {
        const VgaColour *colour =
            &card->colours[colour_number(card, pixel) & card->colour_mask];

        colours_out[pixel] = shown ? (SIX_TO_EIGHT(colour->red) << 16) |
                                         (SIX_TO_EIGHT(colour->green) << 8) |
                                         SIX_TO_EIGHT(colour->blue)
                                   : 0U;
    }
}
