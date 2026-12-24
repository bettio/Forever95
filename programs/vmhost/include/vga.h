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

/* The graphics controller's memory map, and its bit that says that the card shows no text. */
#define VGA_GRAPHICS_MEMORY 0x06U
#define VGA_MEMORY_GRAPHICS 0x01U

/* The attribute controller's, after its sixteen colours. */
#define VGA_ATTRIBUTE_COLOURS 0x10U
#define VGA_ATTRIBUTE_MODE 0x10U
#define VGA_ATTRIBUTE_BORDER 0x11U
#define VGA_ATTRIBUTE_PAGE 0x14U
/* In its mode: blinking, not bright, backgrounds; pages of 16 colours of the DAC's, not of 64. */
#define VGA_MODE_BLINK 0x08U
#define VGA_MODE_PAGES_OF_16 0x80U

/* A colour as the DAC keeps it, six bits each. */
typedef struct
{
    uint8_t red;
    uint8_t green;
    uint8_t blue;
} VgaColour;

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
} Vga;

/** @brief A card whose beam goes by @p counts, no mode set yet */
void vga_start(Vga *card, uint32_t (*counts)(void *context), void *context);

/** @brief Whether the card shows a picture, not text */
bool vga_shows_graphics(const Vga *card);

/** @brief How many lines of the screen the card shows, a line shown twice counted twice */
uint32_t vga_lines(const Vga *card);

/** @brief A port of the card's: false for one it has none of */
bool vga_port_in(Vga *card, uint16_t port, uint8_t *value_out);

/** @brief A port of the card's: false for one it has none of */
bool vga_port_out(Vga *card, uint16_t port, uint8_t value);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_VGA_H_ */
