/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The VGA's registers under DOSHOST (ADR-359), as its documentation has
 * them: what a program writes is kept, but for the bits the card has none
 * of, and read back. What the screen shows is made from them elsewhere, so
 * the real card stays in the mode the desktop is in.
 */
#include "vga.h"

#define PORT_ATTRIBUTE 0x3C0U
#define PORT_ATTRIBUTE_READ 0x3C1U
/* Written, the miscellaneous output; read, the input status 0. */
#define PORT_MISC_WRITE 0x3C2U
#define PORT_ENABLE 0x3C3U
#define PORT_SEQUENCER_INDEX 0x3C4U
#define PORT_SEQUENCER_DATA 0x3C5U
#define PORT_COLOUR_MASK 0x3C6U
/* Written, the colour to read from; read, whether that was the last one set. */
#define PORT_COLOUR_READ 0x3C7U
#define PORT_COLOUR_WRITE 0x3C8U
#define PORT_COLOUR_DATA 0x3C9U
#define PORT_FEATURE_READ 0x3CAU
#define PORT_MISC_READ 0x3CCU
#define PORT_GRAPHICS_INDEX 0x3CEU
#define PORT_GRAPHICS_DATA 0x3CFU
#define PORT_CRTC_INDEX 0x3D4U
#define PORT_CRTC_DATA 0x3D5U
/* Read, the input status 1; written, the feature control. */
#define PORT_STATUS 0x3DAU

/* 3C0h's index. */
#define ATTRIBUTE_INDEX 0x1FU
#define ATTRIBUTE_INDEX_BITS 0x3FU
#define SEQUENCER_INDEX 0x07U
#define GRAPHICS_INDEX 0x0FU
/* 3C2h: a colour monitor answers. */
#define STATUS_0 0x10U
#define ENABLED 0x01U
#define COLOUR_STATE_READ 0x03U
#define COLOUR_BITS 0x3FU
#define COLOUR_PARTS 3U

/* The CRTC's registers that its protection keeps, and the overflow's one bit that it does not. */
#define PROTECTED 0x80U
#define PROTECTED_REGISTERS 0x08U
#define OVERFLOW_COMPARE 0x10U
/* Where the overflow register keeps bits 8 and 9 of the counts of lines. */
#define TOTAL_8 0x01U
#define TOTAL_9 0x20U
#define LINES_8 0x02U
#define LINES_9 0x40U
#define RETRACE_8 0x04U
#define RETRACE_9 0x80U
#define RETRACE_END_BITS 0x0FU

/* 3DAh: no part of the picture is being sent, and the beam goes back to the top. */
#define STATUS_BLANK 0x01U
#define STATUS_RETRACE 0x08U

/*
 * A line of every mode the BIOS sets takes 31.78 us, 37.92 of the timer's
 * counts: 9707 in 256ths of one.
 */
#define COUNT_PARTS 256U
#define LINE_TIME 9707U
/* No more of the time between two reads matters: 0.88 s, and it fits when multiplied. */
#define READ_GAP 0x000FFFFFU

/* The bits each register has. */
static const uint8_t sequencer_bits[VGA_SEQUENCER_REGISTERS] = {0x03, 0x3D, 0x0F, 0x3F, 0x0E};
static const uint8_t graphics_bits[VGA_GRAPHICS_REGISTERS] = {0x0F, 0x0F, 0x0F, 0x1F, 0x03,
                                                              0x7B, 0x0F, 0x0F, 0xFF};
/* After the sixteen colours, of six bits each: from the mode on. */
static const uint8_t attribute_bits[VGA_ATTRIBUTE_REGISTERS - VGA_ATTRIBUTE_COLOURS] = {
    0xEF, 0xFF, 0x3F, 0x0F, 0x0F};

void vga_start(Vga *card, uint32_t (*counts)(void *context), void *context)
{
    for (uint32_t index = 0; index < VGA_COLOURS; index++) {
        card->colours[index] = (VgaColour) {0, 0, 0};
    }
    card->misc = 0;
    card->sequencer_index = 0;
    card->crtc_index = 0;
    card->graphics_index = 0;
    card->attribute_index = VGA_ATTRIBUTE_SHOWN;
    card->attribute_data = false;
    card->colour_mask = 0xFFU;
    card->colour_index = 0;
    card->colour_reading = false;
    card->colour_part = 0;
    card->counts = counts;
    card->context = context;
    card->read_at = counts(context);
    card->beam = 0;
    card->blank = false;
    card->start_written = false;
    card->start_taken = false;
}

bool vga_shows_graphics(const Vga *card)
{
    return (card->graphics[VGA_GRAPHICS_MEMORY] & VGA_MEMORY_GRAPHICS) != 0;
}

bool vga_shows_anything(const Vga *card)
{
    return (card->attribute_index & VGA_ATTRIBUTE_SHOWN) != 0 &&
           (card->sequencer[VGA_SEQUENCER_CLOCK] & VGA_CLOCK_PICTURE_OFF) == 0;
}

/* A count of lines whose bits 8 and 9 are the overflow register's. */
static uint32_t line_count(const Vga *card, uint32_t low, uint8_t bit_8, uint8_t bit_9)
{
    uint8_t overflow = card->crtc[VGA_CRTC_OVERFLOW];
    uint32_t count = card->crtc[low];

    if ((overflow & bit_8) != 0) {
        count += 0x100U;
    }
    if ((overflow & bit_9) != 0) {
        count += 0x200U;
    }

    return count;
}

uint32_t vga_lines(const Vga *card)
{
    return line_count(card, VGA_CRTC_LINES, LINES_8, LINES_9) + 1U;
}

/* The lines from one retrace's start to the next one's. */
static uint32_t frame_lines(const Vga *card)
{
    return line_count(card, VGA_CRTC_TOTAL, TOTAL_8, TOTAL_9) + 2U;
}

/* How far the beam is past the start of the retrace it was after at 3DAh's last read. */
static uint32_t beam_at(const Vga *card, uint32_t now)
{
    return card->beam + ((now - card->read_at) & READ_GAP) * COUNT_PARTS;
}

uint32_t vga_to_retrace(const Vga *card)
{
    uint32_t frame = frame_lines(card) * LINE_TIME;
    uint32_t left = frame - beam_at(card, card->counts(card->context)) % frame;

    return (left + COUNT_PARTS - 1U) / COUNT_PARTS;
}

/*
 * 3DAh. The beam goes by the host's time and the CRTC's counts: 449 lines, 70
 * frames a second, in the modes of 200 and 400 lines, 525 and 60 in those of
 * 480. A retrace lasts two lines, 64 us, and a program that shares the
 * processor with others may not look for longer than that: one that began
 * since the last read shows once, so that whoever waits for a retrace never
 * misses it (PROVISIONAL). The line's own blanking is too short to be told
 * by the time: between two retraces the bit changes at every read, and who
 * waits for either value of it waits for two reads at most.
 */
static uint8_t read_status(Vga *card)
{
    uint32_t total = frame_lines(card);
    uint32_t start = line_count(card, VGA_CRTC_RETRACE_START, RETRACE_8, RETRACE_9);
    uint32_t retrace = (card->crtc[VGA_CRTC_RETRACE_END] - start) & RETRACE_END_BITS;
    uint32_t frame = total * LINE_TIME;
    uint32_t now = card->counts(card->context);
    uint32_t beam = beam_at(card, now);
    bool begun = beam >= frame;

    card->read_at = now;
    card->beam = beam % frame;
    if (begun || card->beam / LINE_TIME < retrace) {
        card->blank = true;
        return STATUS_BLANK | STATUS_RETRACE;
    }

    uint32_t line = (start + card->beam / LINE_TIME) % total;

    card->blank = line >= vga_lines(card) || !card->blank;

    return card->blank ? STATUS_BLANK : 0;
}

/* 3C9h: a colour's red, green and blue one after another, then the next colour's. */
static uint8_t read_colour(Vga *card)
{
    const VgaColour *colour = &card->colours[card->colour_index];
    uint8_t value = card->colour_part == 0   ? colour->red
                    : card->colour_part == 1 ? colour->green
                                             : colour->blue;

    card->colour_part++;
    if (card->colour_part == COLOUR_PARTS) {
        card->colour_part = 0;
        card->colour_index++;
    }

    return value;
}

/* The DAC takes a colour whole, with its third byte. */
static void write_colour(Vga *card, uint8_t value)
{
    card->colour_parts[card->colour_part] = value & COLOUR_BITS;
    card->colour_part++;
    if (card->colour_part == COLOUR_PARTS) {
        card->colours[card->colour_index] =
            (VgaColour) {card->colour_parts[0], card->colour_parts[1], card->colour_parts[2]};
        card->colour_part = 0;
        card->colour_index++;
    }
}

static void place_colour(Vga *card, uint8_t index, bool reading)
{
    card->colour_index = index;
    card->colour_reading = reading;
    card->colour_part = 0;
}

static void write_attribute(Vga *card, uint8_t value)
{
    uint32_t index = card->attribute_index & ATTRIBUTE_INDEX;

    if (!card->attribute_data) {
        card->attribute_index = value & ATTRIBUTE_INDEX_BITS;
    } else if (index < VGA_ATTRIBUTE_COLOURS) {
        card->attribute[index] = value & COLOUR_BITS;
    } else if (index < VGA_ATTRIBUTE_REGISTERS) {
        card->attribute[index] = value & attribute_bits[index - VGA_ATTRIBUTE_COLOURS];
    }
    card->attribute_data = !card->attribute_data;
}

static void write_crtc(Vga *card, uint8_t value)
{
    uint8_t index = card->crtc_index;

    if (index >= VGA_CRTC_REGISTERS) {
        return;
    }
    if (index < PROTECTED_REGISTERS && (card->crtc[VGA_CRTC_RETRACE_END] & PROTECTED) != 0) {
        if (index == VGA_CRTC_OVERFLOW) {
            card->crtc[index] =
                (uint8_t) ((card->crtc[index] & ~OVERFLOW_COMPARE) | (value & OVERFLOW_COMPARE));
        }
        return;
    }
    if ((index == VGA_CRTC_START_HIGH || index == VGA_CRTC_START_LOW) &&
        card->crtc[index] != value) {
        card->start_written = true;
    }
    card->crtc[index] = value;
}

/* A register of a set of @p count, nothing past them. */
static uint8_t read_register(const uint8_t *registers, uint32_t count, uint32_t index)
{
    return index < count ? registers[index] : 0;
}

bool vga_port_in(Vga *card, uint16_t port, uint8_t *value_out)
{
    switch (port) {
    case PORT_ATTRIBUTE:
        *value_out = card->attribute_index;
        return true;
    case PORT_ATTRIBUTE_READ:
        *value_out = read_register(card->attribute, VGA_ATTRIBUTE_REGISTERS,
                                   card->attribute_index & ATTRIBUTE_INDEX);
        return true;
    case PORT_MISC_WRITE:
        *value_out = STATUS_0;
        return true;
    case PORT_ENABLE:
        *value_out = ENABLED;
        return true;
    case PORT_SEQUENCER_INDEX:
        *value_out = card->sequencer_index;
        return true;
    case PORT_SEQUENCER_DATA:
        *value_out = read_register(card->sequencer, VGA_SEQUENCER_REGISTERS, card->sequencer_index);
        return true;
    case PORT_COLOUR_MASK:
        *value_out = card->colour_mask;
        return true;
    case PORT_COLOUR_READ:
        *value_out = card->colour_reading ? COLOUR_STATE_READ : 0;
        return true;
    /* The DAC fetches the colour it is about to give, and is at the next one by then. */
    case PORT_COLOUR_WRITE:
        *value_out = (uint8_t) (card->colour_index + (card->colour_reading ? 1U : 0U));
        return true;
    case PORT_COLOUR_DATA:
        *value_out = read_colour(card);
        return true;
    case PORT_FEATURE_READ:
        *value_out = 0;
        return true;
    case PORT_MISC_READ:
        *value_out = card->misc;
        return true;
    case PORT_GRAPHICS_INDEX:
        *value_out = card->graphics_index;
        return true;
    case PORT_GRAPHICS_DATA:
        *value_out = read_register(card->graphics, VGA_GRAPHICS_REGISTERS, card->graphics_index);
        return true;
    case PORT_CRTC_INDEX:
        *value_out = card->crtc_index;
        return true;
    case PORT_CRTC_DATA:
        *value_out = read_register(card->crtc, VGA_CRTC_REGISTERS, card->crtc_index);
        return true;
    case PORT_STATUS:
        *value_out = read_status(card);
        card->attribute_data = false;
        if ((*value_out & STATUS_RETRACE) != 0 && card->start_written) {
            card->start_written = false;
            card->start_taken = true;
        }
        return true;
    default:
        return false;
    }
}

bool vga_port_out(Vga *card, uint16_t port, uint8_t value)
{
    switch (port) {
    case PORT_ATTRIBUTE:
        write_attribute(card, value);
        return true;
    case PORT_MISC_WRITE:
        card->misc = value;
        return true;
    /* The card stays on, and has no feature to control. */
    case PORT_ENABLE:
    case PORT_STATUS:
        return true;
    case PORT_SEQUENCER_INDEX:
        card->sequencer_index = value & SEQUENCER_INDEX;
        return true;
    case PORT_SEQUENCER_DATA:
        if (card->sequencer_index < VGA_SEQUENCER_REGISTERS) {
            card->sequencer[card->sequencer_index] = value & sequencer_bits[card->sequencer_index];
        }
        return true;
    case PORT_COLOUR_MASK:
        card->colour_mask = value;
        return true;
    case PORT_COLOUR_READ:
        place_colour(card, value, true);
        return true;
    case PORT_COLOUR_WRITE:
        place_colour(card, value, false);
        return true;
    case PORT_COLOUR_DATA:
        write_colour(card, value);
        return true;
    case PORT_GRAPHICS_INDEX:
        card->graphics_index = value & GRAPHICS_INDEX;
        return true;
    case PORT_GRAPHICS_DATA:
        if (card->graphics_index < VGA_GRAPHICS_REGISTERS) {
            card->graphics[card->graphics_index] = value & graphics_bits[card->graphics_index];
        }
        return true;
    case PORT_CRTC_INDEX:
        card->crtc_index = value;
        return true;
    case PORT_CRTC_DATA:
        write_crtc(card, value);
        return true;
    default:
        return false;
    }
}
