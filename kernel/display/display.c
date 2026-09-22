/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "display.h"

#include <stddef.h>

#include "lfb.h"
#include "serial.h"

/* There is one screen, which the hardware makes a single thing. */
static GfxSurface screen;
static bool has_screen;

static void report_unavailable(const char *reason)
{
    serial_write("GUI: display backend multiboot-fb unavailable: ");
    serial_write(reason);
    serial_putc('\n');
}

static void write_channel(const char *name, uint8_t shift, uint8_t bits)
{
    serial_write(name);
    serial_write_dec(shift);
    serial_putc(':');
    serial_write_dec(bits);
}

/* What the loader said, before anything judges it. */
static void report_framebuffer(const BootFramebuffer *framebuffer)
{
    serial_write("GUI: framebuffer addr=");
    serial_write_hex8((uint32_t) (framebuffer->address >> 32));
    serial_write_hex8((uint32_t) framebuffer->address);
    serial_write(" ");
    serial_write_dec(framebuffer->width);
    serial_putc('x');
    serial_write_dec(framebuffer->height);
    serial_write(" pitch=");
    serial_write_dec(framebuffer->pitch);
    serial_write(" bpp=");
    serial_write_dec(framebuffer->bits_per_pixel);
    serial_write(" type=");
    serial_write_dec(framebuffer->type);
    write_channel(" r=", framebuffer->red_shift, framebuffer->red_bits);
    write_channel(" g=", framebuffer->green_shift, framebuffer->green_bits);
    write_channel(" b=", framebuffer->blue_shift, framebuffer->blue_bits);
    serial_putc('\n');
}

void display_init(const BootInfo *boot_info, DeviceMap *map)
{
    const char *reason = NULL;

    if (!boot_info->has_framebuffer) {
        report_unavailable("no_framebuffer_info");
        return;
    }

    report_framebuffer(&boot_info->framebuffer);

    if (!lfb_open(&boot_info->framebuffer, map, &screen, &reason)) {
        report_unavailable(reason);
        return;
    }

    has_screen = true;

    serial_write("GUI: display multiboot-fb ");
    serial_write_dec(screen.width);
    serial_putc('x');
    serial_write_dec(screen.height);
    serial_write(" bpp=32 pitch=");
    serial_write_dec(screen.pitch);
    serial_putc('\n');
}

GfxSurface *display_surface(void)
{
    return has_screen ? &screen : NULL;
}
