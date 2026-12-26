/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: the ABI's names, which the kernel builds from too. */

#ifndef FOREVER95_DISPLAY_SERVER_H
#define FOREVER95_DISPLAY_SERVER_H

#include <stdint.h>

/*
 * A display server's page for the kernel (ADR-402): the server lays out the
 * magic and the version and offers the page with its surface
 * (COMPONENT_CALL_OFFER_DISPLAY); the kernel writes the surface's shape, then
 * posts what it drew, one rectangle at a time, and the server answers each
 * post once what it covers is on the screen. Since version 3 the page is two:
 * the second holds the pointer's colours (DisplayPointerColours); since
 * version 6 it is three, and the third holds those of a 256-colour buffer
 * (DisplayBufferColours).
 */
#define DISPLAY_SERVER_MAGIC 0x50534446U
#define DISPLAY_SERVER_VERSION 6U
#define DISPLAY_SERVER_REGION_SIZE 0x3000U
/* The most sizes a server lists (version 2). */
#define DISPLAY_SERVER_MODES 32U

/* The surface's pixels: 32 bits each, blue in the low byte, the high byte unused. */
#define DISPLAY_FORMAT_XRGB8888 1U
/* Version 3: an exclusive program's 16-bit words, blue lowest. */
#define DISPLAY_FORMAT_RGB565 2U
#define DISPLAY_FORMAT_RGB555 3U
/* Version 6: an exclusive program's bytes, each an index into the third page's colours. */
#define DISPLAY_FORMAT_INDEX8 4U

/* An exclusive program's buffers at most (version 3): a front one and three back ones. */
#define DISPLAY_SERVER_BUFFERS 4U
/* The pointer's side, in pixels (version 3). */
#define DISPLAY_POINTER_SIZE 32U
/* The most rectangles of the desktop a post draws over a shown buffer (version 5). */
#define DISPLAY_OVERLAY_MAX 16U

/* A size the server can show the desktop at. */
typedef struct
{
    uint32_t width;
    uint32_t height;
} DisplayMode;

/* A rectangle of the screen, right and bottom outside it (version 5). */
typedef struct
{
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} DisplayRect;

typedef struct
{
    uint32_t magic;
    uint32_t version;
    /* The surface, written by the kernel as it takes the offer. */
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t format;
    /*
     * The kernel's post: its number and the rectangle drawn since the last,
     * right and bottom exclusive. The kernel writes them only while the last
     * post is answered.
     */
    volatile uint32_t posted;
    volatile int32_t left;
    volatile int32_t top;
    volatile int32_t right;
    volatile int32_t bottom;
    /* The server's answer: the last post that is on the screen. */
    volatile uint32_t presented;
    /*
     * Version 2 (ADR-404). The sizes the server can show the desktop at, each
     * once, smallest first, written by the server once it knows them.
     */
    volatile uint32_t mode_count;
    volatile DisplayMode modes[DISPLAY_SERVER_MODES];
    /*
     * The kernel's mode request, written while no post is out: its number,
     * the size, and the new surface, where the kernel mapped it in the
     * server's space and its rows' pitch; the kernel has already written the
     * surface's shape above. The server's answer: the request's number, and
     * 0 once the screen shows that size, or -1 when it cannot (the kernel
     * then puts the old surface back).
     */
    volatile uint32_t requested;
    volatile uint32_t request_width;
    volatile uint32_t request_height;
    volatile uint32_t request_surface;
    volatile uint32_t request_pitch;
    volatile uint32_t answered;
    volatile int32_t answer;
    /*
     * Version 3 (ADR-415): what a post shows. 0 is the desktop; 1 to
     * DISPLAY_SERVER_BUFFERS is that buffer of an exclusive program's, its
     * words in @c buffer_format, @c buffer_width by @c buffer_height, rows
     * @c buffer_pitch apart, mapped in the server's space at @c buffer_at,
     * all written by the kernel before the post that first names them.
     */
    volatile uint32_t source;
    volatile uint32_t buffer_format;
    volatile uint32_t buffer_width;
    volatile uint32_t buffer_height;
    volatile uint32_t buffer_pitch;
    volatile uint32_t buffer_at[DISPLAY_SERVER_BUFFERS];
    /*
     * The pointer over a buffer, as a card's cursor shows over an exclusive
     * program's screen: whether it shows, where its picture's top left is,
     * and the picture's AND mask, rows of four bytes, highest bit first; its
     * colours are the second page's. Each pixel is the screen's ANDed with the
     * mask and then XORed with the colour, as Windows draws a cursor. The
     * kernel changes them only while no post is out, and posts the boxes the
     * pointer leaves and takes.
     */
    volatile uint32_t pointer_shown;
    volatile int32_t pointer_left;
    volatile int32_t pointer_top;
    volatile uint8_t pointer_and[DISPLAY_POINTER_SIZE * DISPLAY_POINTER_SIZE / 8U];
    /*
     * Version 4: where in the server's space the kernel mapped a buffer of
     * the buffers' own size and shape, read and written by the server alone:
     * its copy of the words the screen shows, so that it writes the card's
     * memory only where they change. 0 for none. Written with the buffers.
     */
    volatile uint32_t shown_copy_at;
    /* Version 4: counted up each time the kernel writes a new picture for the pointer. */
    volatile uint32_t pointer_picture;
    /*
     * Version 4: the card's memory in bytes, as its BIOS says (VBE's
     * TotalMemory), written by the server once it has read the card; 0 while
     * it knows of none.
     */
    volatile uint32_t card_memory;
    /*
     * Version 5: the windows above an exclusive program's own, which Windows
     * 95's GDI draws on the screen over its picture (ADR-417): rectangles of
     * the desktop, in the buffers' coordinates, drawn over a shown buffer and
     * under the pointer; and a number the kernel counts up whenever they, or
     * what the desktop shows in them, change. Written with a buffer's post.
     */
    volatile uint32_t overlay_count;
    volatile uint32_t overlay_changed;
    volatile DisplayRect overlay[DISPLAY_OVERLAY_MAX];
    /*
     * Version 6: counted up each time the kernel writes the third page's
     * colours, which it does with a post and only while none is out. A change
     * shows everywhere at once though no byte of the buffer changed, so the
     * post that carries one is whole.
     */
    volatile uint32_t colours_changed;
} DisplayServerHeader;

/* The second page (version 3): the pointer's XOR colours, 0x00RRGGBB, row by row. */
typedef struct
{
    volatile uint32_t xor_colour[DISPLAY_POINTER_SIZE * DISPLAY_POINTER_SIZE];
} DisplayPointerColours;

#define DISPLAY_POINTER_COLOURS_AT 0x1000U

/* How many colours a byte names. */
#define DISPLAY_BUFFER_COLOURS 256U

/* The third page (version 6): what the bytes of a DISPLAY_FORMAT_INDEX8 buffer show, 0x00RRGGBB. */
typedef struct
{
    volatile uint32_t colour[DISPLAY_BUFFER_COLOURS];
} DisplayBufferColours;

#define DISPLAY_BUFFER_COLOURS_AT 0x2000U

_Static_assert(sizeof(DisplayServerHeader) <= DISPLAY_POINTER_COLOURS_AT,
               "the header is the region's first page");

/* A framebuffer as COMPONENT_CALL_MAP_FRAMEBUFFER describes the boot loader's. */
typedef struct
{
    uint32_t address;
    uint32_t width;
    uint32_t height;
    uint32_t pitch;
    uint32_t bits_per_pixel;
    uint8_t red_shift;
    uint8_t red_bits;
    uint8_t green_shift;
    uint8_t green_bits;
    uint8_t blue_shift;
    uint8_t blue_bits;
    uint8_t reserved[2];
} DisplayFramebuffer;

/**
 * @brief Offer the kernel a display (COMPONENT_CALL_OFFER_DISPLAY)
 *
 * @return 1 when the kernel takes it, 0 when it has one already
 */
uint32_t forever95_offer_display(DisplayServerHeader *header, void *surface, uint32_t channel);

/**
 * @brief Map a framebuffer (COMPONENT_CALL_MAP_FRAMEBUFFER)
 *
 * @param address Its physical address, or 0 for the boot loader's
 * @param size How many bytes, from address
 * @param at Where in the component, a free 64 KiB boundary
 * @param[out] described With address 0, the boot loader's framebuffer
 * @return 1 when mapped, 0 when refused
 */
uint32_t forever95_map_framebuffer(uint32_t address, uint32_t size, void *at,
                                   DisplayFramebuffer *described);

#endif
