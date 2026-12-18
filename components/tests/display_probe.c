/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A display server of the tests' own (ADR-402): it offers the kernel its page
 * and its surface, then answers each post once it has read what it covers,
 * saying the rectangle and the sum of the pixels there. It asks for the
 * framebuffers the kernel must refuse, RAM, one too large and the boot
 * loader's on a boot that had none, and for one it may map.
 */

#include <stdint.h>

#include "microkit.h"
#include "test_print.h"

#include "forever95/display_server.h"

/* The start list leaves it unused, for the kernel. */
#define KERNEL 1U
/* Where the framebuffers asked for go: past the surface's map. */
#define FRAMEBUFFER_AT ((void *) 0x20000000)
/* A range of QEMU's machine with no RAM in it: its standard card's. */
#define NO_RAM 0xFD000000U

uintptr_t control_at;
uintptr_t surface_at;

/* The surface the desktop is in: the offered one until a mode request names another. */
static uintptr_t pixels_at;

static void print_hex(uint32_t value)
{
    static const char hex[] = "0123456789ABCDEF";

    for (uint32_t i = 8; i > 0; i--) {
        microkit_dbg_putc(hex[(value >> ((i - 1U) * 4U)) & 0xFU]);
    }
}

static void ask_framebuffers(void)
{
    DisplayFramebuffer described;

    if (forever95_map_framebuffer(0x00100000U, 0x1000U, FRAMEBUFFER_AT, &described) == 0) {
        microkit_dbg_puts("RAM refused\n");
    }
    if (forever95_map_framebuffer(NO_RAM, 0x2000000U, FRAMEBUFFER_AT, &described) == 0) {
        microkit_dbg_puts("a framebuffer too large refused\n");
    }
    if (forever95_map_framebuffer(0, 0, FRAMEBUFFER_AT, &described) == 0) {
        microkit_dbg_puts("no boot framebuffer\n");
    }
    if (forever95_map_framebuffer(NO_RAM, 0x1000U, FRAMEBUFFER_AT, &described) == 1) {
        microkit_dbg_puts("a range with no RAM mapped\n");
    }
}

/* Its sizes, smallest first, and one no desktop can have, which the kernel leaves out. */
static void list_sizes(DisplayServerHeader *header)
{
    static const DisplayMode sizes[] = {{16, 16}, {640, 480}, {800, 600}, {1024, 768}};

    for (uint32_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        header->modes[i].width = sizes[i].width;
        header->modes[i].height = sizes[i].height;
    }
    header->mode_count = sizeof(sizes) / sizeof(sizes[0]);
}

static uint32_t sum_of(uintptr_t pixels, uint32_t pitch, int32_t left, int32_t top, int32_t right,
                       int32_t bottom)
{
    uint32_t sum = 0;

    for (int32_t y = top; y < bottom; y++) {
        const uint32_t *row = (const uint32_t *) (pixels + (uint32_t) y * pitch);

        for (int32_t x = left; x < right; x++) {
            sum += row[x];
        }
    }

    return sum;
}

/*
 * A mode request (ADR-404): 1024x768 refused, as a card that cannot show it;
 * any other size taken, the sum of the surface the kernel moved the desktop
 * into said.
 */
static void answer(DisplayServerHeader *header)
{
    uint32_t number = header->requested;
    uint32_t width = header->request_width;
    uint32_t height = header->request_height;

    microkit_dbg_puts("mode ");
    test_print_number(number);
    microkit_dbg_puts(": ");
    test_print_number(width);
    microkit_dbg_puts("x");
    test_print_number(height);
    if (width == 1024U) {
        microkit_dbg_puts(" refused\n");
        header->answer = -1;
    } else {
        pixels_at = header->request_surface;
        microkit_dbg_puts(" at ");
        print_hex(header->request_surface);
        microkit_dbg_puts(", pitch ");
        test_print_number(header->request_pitch);
        microkit_dbg_puts(", sum ");
        print_hex(
            sum_of(pixels_at, header->request_pitch, 0, 0, (int32_t) width, (int32_t) height));
        microkit_dbg_puts("\n");
        header->answer = 0;
    }
    header->answered = number;
    microkit_notify(KERNEL);
}

void init(void)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;

    header->magic = DISPLAY_SERVER_MAGIC;
    header->version = DISPLAY_SERVER_VERSION;
    pixels_at = surface_at;
    list_sizes(header);
    if (forever95_offer_display(header, (void *) surface_at, KERNEL) != 1) {
        microkit_dbg_puts("offer refused\n");
        return;
    }
    microkit_dbg_puts("offer taken: ");
    test_print_number(header->width);
    microkit_dbg_puts("x");
    test_print_number(header->height);
    microkit_dbg_puts(", pitch ");
    test_print_number(header->pitch);
    microkit_dbg_puts("\n");
    ask_framebuffers();
}

void notified(microkit_channel ch)
{
    DisplayServerHeader *header = (DisplayServerHeader *) control_at;

    if (ch != KERNEL) {
        return;
    }
    if (header->requested != header->answered) {
        answer(header);
        return;
    }

    uint32_t posted = header->posted;

    if (posted == header->presented) {
        return;
    }

    uint32_t sum =
        sum_of(pixels_at, header->pitch, header->left, header->top, header->right, header->bottom);
    microkit_dbg_puts("post ");
    test_print_number(posted);
    microkit_dbg_puts(": ");
    test_print_number((unsigned int) header->left);
    microkit_dbg_puts(",");
    test_print_number((unsigned int) header->top);
    microkit_dbg_puts(",");
    test_print_number((unsigned int) header->right);
    microkit_dbg_puts(",");
    test_print_number((unsigned int) header->bottom);
    microkit_dbg_puts(" sum ");
    print_hex(sum);
    microkit_dbg_puts("\n");
    header->presented = posted;
    microkit_notify(KERNEL);
}
