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
 * post once what it covers is on the screen.
 */
#define DISPLAY_SERVER_MAGIC 0x50534446U
#define DISPLAY_SERVER_VERSION 2U
#define DISPLAY_SERVER_REGION_SIZE 0x1000U
/* The most sizes a server lists (version 2). */
#define DISPLAY_SERVER_MODES 32U

/* The surface's pixels: 32 bits each, blue in the low byte, the high byte unused. */
#define DISPLAY_FORMAT_XRGB8888 1U

/* A size the server can show the desktop at. */
typedef struct
{
    uint32_t width;
    uint32_t height;
} DisplayMode;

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
} DisplayServerHeader;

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
