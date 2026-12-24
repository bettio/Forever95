/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The VGA a DOS program finds under DOSHOST: its registers behind their
 * ports, the DAC's colours, and the beam 3DAh tells of, which goes by the
 * host's time. Portable C; the BIOS over it is video.c's.
 */

#ifndef _VMHOST_VGA_H_
#define _VMHOST_VGA_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define VGA_SEQUENCER_REGISTERS 0x05U
#define VGA_CRTC_REGISTERS 0x19U
#define VGA_GRAPHICS_REGISTERS 0x09U
#define VGA_ATTRIBUTE_REGISTERS 0x15U
#define VGA_COLOURS 256U
/* The card's memory: a VGA's 256 KB, and more for VESA's modes. */
#define VGA_CARD_MEMORY 0x100000U
/* A VGA's four planes, one after another at its beginning. */
#define VGA_PLANES 4U
#define VGA_PLANE_SIZE 0x10000U

/* The sequencer's: its clock, with a bit that turns the picture off; how memory is laid out. */
#define VGA_SEQUENCER_CLOCK 0x01U
#define VGA_CLOCK_PICTURE_OFF 0x20U
/* Each dot is as wide as two. */
#define VGA_CLOCK_HALVED 0x08U
/* Which planes a write reaches. */
#define VGA_SEQUENCER_PLANES 0x02U
#define VGA_SEQUENCER_MEMORY 0x04U
/* In it: four pixels of 256 colours, one in each plane, are four bytes one after another. */
#define VGA_SEQUENCER_CHAINED 0x08U

/* The CRTC's: the last column shown; bits 8 and 9 of the counts of lines; a cell's last line. */
#define VGA_CRTC_COLUMNS 0x01U
#define VGA_CRTC_TOTAL 0x06U
#define VGA_CRTC_OVERFLOW 0x07U
#define VGA_CRTC_HEIGHT 0x09U
#define VGA_CRTC_CURSOR_START 0x0AU
#define VGA_CRTC_CURSOR_END 0x0BU
#define VGA_CRTC_START_HIGH 0x0CU
#define VGA_CRTC_START_LOW 0x0DU
#define VGA_CRTC_CURSOR_HIGH 0x0EU
#define VGA_CRTC_CURSOR_LOW 0x0FU
#define VGA_CRTC_RETRACE_START 0x10U
/* Its low four bits; its top bit keeps registers 0 to 7 from being written. */
#define VGA_CRTC_RETRACE_END 0x11U
#define VGA_CRTC_LINES 0x12U
/* How far the next row starts, in units of two addresses. */
#define VGA_CRTC_PITCH 0x13U
/* Each place counted is four bytes of a plane, by a bit here; one, by a bit there; else two. */
#define VGA_CRTC_UNDERLINE 0x14U
#define VGA_UNDERLINE_BY_FOUR 0x40U
#define VGA_CRTC_MODE 0x17U
#define VGA_CRTC_MODE_BY_ONE 0x40U
/* Off, a row's odd lines are 8 KB after its even ones. */
#define VGA_CRTC_MODE_WHOLE 0x01U
/* The line after which the picture goes on from the memory's beginning, bits 8 and 9 elsewhere. */
#define VGA_CRTC_COMPARE 0x18U
#define VGA_OVERFLOW_COMPARE 0x10U
#define VGA_HEIGHT_COMPARE 0x40U

/*
 * The graphics controller's: a colour, a bit a plane, and which planes are
 * written with it whatever the processor writes; the colour a read compares
 * with; how far the processor's byte is turned, and what is done with it and
 * the latches; the plane a read gives.
 */
#define VGA_GRAPHICS_COLOUR 0x00U
#define VGA_GRAPHICS_COLOURED 0x01U
#define VGA_GRAPHICS_COMPARED 0x02U
#define VGA_GRAPHICS_FUNCTION 0x03U
#define VGA_GRAPHICS_READ_PLANE 0x04U
/* Its mode: how a write goes, and a read; pixels of 256 colours. */
#define VGA_GRAPHICS_MODE 0x05U
#define VGA_GRAPHICS_WRITE 0x03U
#define VGA_GRAPHICS_READ_COMPARES 0x08U
/* Two bits a pixel, one after another, as a CGA has them. */
#define VGA_GRAPHICS_TWO_BITS 0x20U
#define VGA_GRAPHICS_256 0x40U
/* Its memory map, and the bit there that says that the card shows no text. */
#define VGA_GRAPHICS_MEMORY 0x06U
#define VGA_MEMORY_GRAPHICS 0x01U
/* Where the processor finds the memory: these two bits, and their value for A000h's 64 KB. */
#define VGA_MEMORY_PLACE 0x0CU
#define VGA_MEMORY_AT_A000 0x04U
#define VGA_MEMORY_AT_B800 0x0CU
/* The planes a comparing read looks at, and the bits of a byte that a write changes. */
#define VGA_GRAPHICS_CARED 0x07U
#define VGA_GRAPHICS_BITS 0x08U

/* 3C0h's bit beside a register's index: the picture is shown. */
#define VGA_ATTRIBUTE_SHOWN 0x20U
/* The attribute controller's, after its sixteen colours. */
#define VGA_ATTRIBUTE_COLOURS 0x10U
#define VGA_ATTRIBUTE_MODE 0x10U
#define VGA_ATTRIBUTE_BORDER 0x11U
/* Which planes are seen, and how many dots of each row's first byte are not. */
#define VGA_ATTRIBUTE_PLANES 0x12U
#define VGA_ATTRIBUTE_PAN 0x13U
#define VGA_ATTRIBUTE_PAGE 0x14U
/*
 * In its mode: blinking, not bright, backgrounds; the lines past the compared one are not
 * moved by the dots left out; two dots a pixel, as one of 256 colours takes; pages of 16
 * colours of the DAC's, not of 64.
 */
#define VGA_MODE_BLINK 0x08U
#define VGA_MODE_SPLIT_STAYS 0x20U
#define VGA_MODE_TWO_DOTS 0x40U
#define VGA_MODE_PAGES_OF_16 0x80U

/* A colour as the DAC keeps it, six bits each. */
typedef struct
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} VgaColour;

/*
 * A picture that a VGA's registers cannot tell, larger than a segment: a byte
 * a pixel, one after another in the card's memory. VESA's BIOS sets it up.
 */
typedef struct
{
    /* It is what the card shows, whatever the registers say. */
    bool shown;
    uint16_t width;
    uint16_t height;
    /* A row's bytes, more than are seen when a program asks for it, and the first pixel's place. */
    uint32_t pitch;
    uint32_t start;
} VgaLarge;

typedef struct
{
    uint8_t misc;
    uint8_t sequencer[VGA_SEQUENCER_REGISTERS];
    uint8_t crtc[VGA_CRTC_REGISTERS];
    uint8_t graphics[VGA_GRAPHICS_REGISTERS];
    uint8_t attribute[VGA_ATTRIBUTE_REGISTERS];
    uint8_t sequencer_index;
    uint8_t crtc_index;
    uint8_t graphics_index;
    uint8_t attribute_index;
    /* The attribute controller's flip-flop: 3C0h takes a register's value next, not an index. */
    bool attribute_data;
    VgaColour colours[VGA_COLOURS];
    /* What a pixel is cut to before the DAC looks its colour up. */
    uint8_t colour_mask;
    VgaLarge large;
    /* What each plane had where the processor last read: a write can put it, or some of it, back. */
    uint8_t latches[VGA_PLANES];
    /* Which colour 3C9h is at, whether 3C7h put it there, to read, and how far into it. */
    uint8_t colour_index;
    bool colour_reading;
    uint8_t colour_part;
    uint8_t colour_parts[3];
    /* The host's timer, 1193182 counts a second. */
    uint32_t (*counts)(void *context);
    void *context;
    /* Its count at 3DAh's last read, and how far the beam was then past a retrace's start. */
    uint32_t read_at;
    uint32_t beam;
    /* Whether that read said that nothing was being shown. */
    bool blank;
    /*
     * The picture starts elsewhere since the last retrace a program saw, and
     * has been taken from there at one: the screen shows it from then on.
     */
    bool start_written;
    bool start_taken;
} Vga;

/** @brief A card whose beam goes by @p counts, no mode set yet */
void vga_start(Vga *card, uint32_t (*counts)(void *context), void *context);

/** @brief Whether the card shows a picture, not text */
bool vga_shows_graphics(const Vga *card);

/** @brief Whether it shows anything: a program turns the screen off, and on again, by its registers */
bool vga_shows_anything(const Vga *card);

/** @brief How many lines of the screen the card shows, a line shown twice counted twice */
uint32_t vga_lines(const Vga *card);

/** @brief How many of the timer's counts are left until a retrace begins, never none */
uint32_t vga_to_retrace(const Vga *card);

/** @brief A port of the card's: false for one it has none of */
bool vga_port_in(Vga *card, uint16_t port, uint8_t *value_out);

/** @brief A port of the card's: false for one it has none of */
bool vga_port_out(Vga *card, uint16_t port, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VGA_H_ */
