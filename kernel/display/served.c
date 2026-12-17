/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The desktop a display server presents (ADR-402). The server offers its
 * page and its surface; the kernel moves the desktop into the surface and
 * draws there from then on, and tells the server what it drew: one rectangle,
 * the union of what was drawn since the last, posted where the kernel lock is
 * given up once the server has answered the last post. The page's post is
 * written only while nothing is out, so the server never reads half of one.
 */

#include "served.h"

#include "display.h"
#include "display_server.h"
#include "physmap.h"
#include "scheduler.h"
#include "serial.h"
#include "thread.h"
#include "thread_pool.h"

/* How long a frame waits for the server, in ticks: two seconds. */
#define FLUSH_TICKS 200U

static struct
{
    bool in_use;
    Component *server;
    uint32_t server_generation;
    uint32_t channel;
    ComponentRegion *control;
    ComponentRegion *pixels;
    DisplayServerHeader *header;
    GfxSurface surface;
    /* What was drawn and not posted yet. */
    bool pending;
    int32_t left;
    int32_t top;
    int32_t right;
    int32_t bottom;
} served;

bool display_is_served(void)
{
    return served.in_use;
}

static void post(void)
{
    if (!served.in_use || !served.pending) {
        return;
    }

    DisplayServerHeader *header = served.header;
    uint32_t posted = header->posted;

    if (header->presented != posted) {
        return;
    }
    header->left = served.left;
    header->top = served.top;
    header->right = served.right;
    header->bottom = served.bottom;
    /* The rectangle is whole before the number says there is one. */
    __asm__ __volatile__("" : : : "memory");
    header->posted = posted + 1U;
    served.pending = false;
    component_notify_from_kernel(served.server, served.server_generation, served.channel);
}

void display_damage(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (!served.in_use) {
        return;
    }
    if (left < 0) {
        left = 0;
    }
    if (top < 0) {
        top = 0;
    }
    if (right > (int32_t) served.surface.width) {
        right = (int32_t) served.surface.width;
    }
    if (bottom > (int32_t) served.surface.height) {
        bottom = (int32_t) served.surface.height;
    }
    if (left >= right || top >= bottom) {
        return;
    }
    if (!served.pending) {
        served.left = left;
        served.top = top;
        served.right = right;
        served.bottom = bottom;
        served.pending = true;
        return;
    }
    served.left = left < served.left ? left : served.left;
    served.top = top < served.top ? top : served.top;
    served.right = right > served.right ? right : served.right;
    served.bottom = bottom > served.bottom ? bottom : served.bottom;
}

void display_serve_pending(void)
{
    post();
}

bool display_served_offer(Component *server, ComponentRegion *control, ComponentRegion *surface,
                          uint32_t channel)
{
    GfxSurface view;

    if (served.in_use ||
        gfx_surface_init(&view, phys_to_virt(surface->frames.base), DISPLAY_DESKTOP_WIDTH,
                         DISPLAY_DESKTOP_HEIGHT, DISPLAY_DESKTOP_WIDTH * GFX_BYTES_PER_PIXEL,
                         gfx_format_xrgb8888()) != GfxSurfaceOk) {
        return false;
    }

    served.in_use = true;
    served.server = server;
    served.server_generation = server->generation;
    served.channel = channel;
    served.control = control;
    served.pixels = surface;
    served.header = phys_to_virt(control->frames.base);
    served.surface = view;
    component_region_hold(control);
    component_region_hold(surface);

    DisplayServerHeader *header = served.header;

    header->width = view.width;
    header->height = view.height;
    header->pitch = view.pitch;
    header->format = DISPLAY_FORMAT_XRGB8888;
    header->posted = 0;
    header->presented = 0;
    display_desktop_move(&view);

    serial_write("GUI: desktop served by ");
    serial_write(server->name);
    serial_write(" ");
    serial_write_dec(view.width);
    serial_putc('x');
    serial_write_dec(view.height);
    serial_putc('\n');

    served.pending = false;
    display_damage(0, 0, (int32_t) view.width, (int32_t) view.height);
    post();

    return true;
}

void display_served_notified(void)
{
    post();
}

void display_served_server_ended(const Component *server)
{
    if (!served.in_use || served.server != server) {
        return;
    }
    served.in_use = false;
    /* With no memory for it, the desktop stays in the surface, which is never given back. */
    if (!display_desktop_to_memory()) {
        serial_write_line("GUI: desktop stays in the display server's surface");
        return;
    }
    component_region_unhold(served.control);
    component_region_unhold(served.pixels);
    serial_write_line("GUI: desktop back in memory");
}

static bool in_thread(void)
{
    Thread *thread = thread_current();

    return thread != NULL && thread->state == ThreadRunning;
}

bool display_flush(void)
{
    if (!served.in_use) {
        return true;
    }
    display_damage(0, 0, (int32_t) served.surface.width, (int32_t) served.surface.height);
    for (uint32_t tick = 0; tick < FLUSH_TICKS; tick++) {
        post();
        if (!served.in_use) {
            return true;
        }
        if (!served.pending && served.header->presented == served.header->posted) {
            return true;
        }
        if (in_thread()) {
            thread_sleep(1);
        } else {
            scheduler_run();
        }
    }
    serial_write_line("GUI: the display server did not present in time");

    return false;
}
