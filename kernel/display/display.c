/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "display.h"

#include <stddef.h>

#include "lfb.h"
#include "libk.h"
#include "memfb.h"
#include "serial.h"

/* There is one screen, which the hardware makes a single thing. */
static GfxSurface screen;
static bool has_screen;

/* What the loader handed over, kept for a display server (ADR-402): its framebuffer, usable or not.
 */
static const BootInfo *boot_info_kept;

static MemFb headless;
static PhysAllocator *memory;

/*
 * The surface the window system draws on: the screen's, the memfb's, or a
 * display server's (ADR-402). It is one record whose pixels move when a
 * server takes the desktop or goes, so whatever holds the surface follows.
 */
static GfxSurface desktop_surface;
static bool has_desktop;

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

    boot_info_kept = boot_info;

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

bool display_init_desktop(PhysAllocator *allocator)
{
    memory = allocator;
    if (has_screen) {
        desktop_surface = screen;
        has_desktop = true;
        serial_write_line("GUI: desktop multiboot-fb");
        return true;
    }

    if (memfb_create(allocator, DISPLAY_DESKTOP_WIDTH, DISPLAY_DESKTOP_HEIGHT,
                     DISPLAY_DESKTOP_WIDTH * GFX_BYTES_PER_PIXEL, &headless) != MemFbOk) {
        serial_write_line("GUI: desktop unavailable");
        return false;
    }

    desktop_surface = headless.surface;
    has_desktop = true;
    serial_write_line("GUI: desktop memfb 640x480");

    return true;
}

GfxSurface *display_desktop(void)
{
    return has_desktop ? &desktop_surface : NULL;
}

const BootInfo *display_boot_info(void)
{
    return boot_info_kept;
}

PhysAllocator *display_memory(void)
{
    return memory;
}

/* What the desktop shows, into a surface of another layout: as many rows and columns as both have.
 */
static void copy_desktop(GfxSurface *to, const GfxSurface *from)
{
    uint32_t width = to->width < from->width ? to->width : from->width;
    uint32_t height = to->height < from->height ? to->height : from->height;
    bool same = memcmp(&to->format, &from->format, sizeof(to->format)) == 0;

    for (uint32_t y = 0; y < height; y++) {
        uint32_t *into = gfx_surface_row(to, y);
        const uint32_t *out_of = gfx_surface_row(from, y);

        if (same) {
            memcpy(into, out_of, width * GFX_BYTES_PER_PIXEL);
            continue;
        }
        for (uint32_t x = 0; x < width; x++) {
            into[x] = gfx_surface_pack(to, gfx_surface_unpack(from, out_of[x]));
        }
    }
}

void display_desktop_move(const GfxSurface *to)
{
    if (!has_desktop) {
        return;
    }
    copy_desktop((GfxSurface *) to, &desktop_surface);
    desktop_surface = *to;
}

bool display_desktop_to_memory(void)
{
    if (!has_desktop) {
        return false;
    }
    uint32_t width = desktop_surface.width;
    uint32_t height = desktop_surface.height;

    /* The desktop comes back at the size it has now, which a mode change may have made another. */
    if (headless.surface.pixels != NULL &&
        (headless.surface.width != width || headless.surface.height != height)) {
        memfb_destroy(memory, &headless);
    }
    if (headless.surface.pixels == NULL &&
        memfb_create(memory, width, height, width * GFX_BYTES_PER_PIXEL, &headless) != MemFbOk) {
        return false;
    }
    copy_desktop(&headless.surface, &desktop_surface);
    desktop_surface = headless.surface;

    return true;
}
