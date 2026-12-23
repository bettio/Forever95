/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gfx_suites.h"

#include "boot_memory.h"
#include "cpu.h"
#include "display.h"
#include "gfx_scene.h"
#include "hash.h"
#include "ioport.h"
#include "irq.h"
#include "libk.h"
#include "memfb.h"
#include "paging.h"
#include "physmap.h"
#include "qemu_test.h"
#include "serial.h"
#include "served.h"

#define MEMFB_SUITE "gfx.memfb"
#define DEVICE_MAP_SUITE "mm.device_map"
#define LFB_SUITE "gfx.lfb"
#define NO_FRAMEBUFFER_SUITE "gfx.no_framebuffer"
#define SCREENDUMP_SUITE "gfx.screendump"

#define COM1_DATA 0x3F8
#define COM1_LINE_STATUS 0x3FD
#define LINE_STATUS_DATA_READY 0x01

/*
 * VGA text memory: device memory every PC has, in the hole below 1 MiB that
 * the direct map covers too, so a mapping in the device window can be checked
 * against a second view of the same bytes.
 */
#define VGA_TEXT_BASE 0xB8000U
#define VGA_TEXT_SIZE 0x8000U
#define PATTERN 0x5AA5C33CU

/* Sixteen pixels of padding per row, which nothing may draw into or hash. */
#define PADDED_PITCH (GFX_SCENE_WIDTH * GFX_BYTES_PER_PIXEL + 64U)

static void hex_of(const GfxSurface *surface, char hex[SHA256_HEX_SIZE])
{
    uint8_t digest[SHA256_DIGEST_SIZE];

    irq_window_enter();
    gfx_surface_hash(surface, digest);
    irq_window_leave();
    sha256_to_hex(digest, hex);
}

/* The line the build holds the frame to (ADR-070). */
static void report_frame_hash(const char *scene, const GfxSurface *surface, const char *hex)
{
    serial_write("GUI_FRAME_HASH: scene=");
    serial_write(scene);
    serial_write(" fmt=rgb24 w=");
    serial_write_dec(surface->width);
    serial_write(" h=");
    serial_write_dec(surface->height);
    serial_write(" sha256=");
    serial_write(hex);
    serial_putc('\n');
}

void gfx_suites_report_shown(const char *scene)
{
    uint8_t digest[SHA256_DIGEST_SIZE];
    char hex[SHA256_HEX_SIZE];
    uint32_t width = 0;
    uint32_t height = 0;

    irq_window_enter();
    bool shown = display_shown_hash(digest, &width, &height);
    irq_window_leave();
    if (!shown) {
        return;
    }
    sha256_to_hex(digest, hex);
    serial_write("GUI_FRAME_HASH: scene=");
    serial_write(scene);
    serial_write(" fmt=rgb24 w=");
    serial_write_dec(width);
    serial_write(" h=");
    serial_write_dec(height);
    serial_write(" sha256=");
    serial_write(hex);
    serial_putc('\n');
}

static bool probe_scene(const GfxSurface *surface)
{
    int failed = -1;
    bool probed = gfx_scene_probe_primitives(surface, &failed);

    if (!probed) {
        serial_write("DEBUG: scene_probe_failed=");
        serial_write_dec((uint32_t) failed);
        serial_putc('\n');
    }

    return probed;
}

static bool padding_untouched(const GfxSurface *surface, uint32_t sentinel)
{
    uint32_t words = (surface->pitch / GFX_BYTES_PER_PIXEL) - surface->width;

    for (uint32_t y = 0; y < surface->height; y++) {
        const uint32_t *padding = gfx_surface_row(surface, y) + surface->width;
        for (uint32_t i = 0; i < words; i++) {
            if (padding[i] != sentinel) {
                return false;
            }
        }
    }

    return true;
}

/*
 * Scene A on a memory surface: the pixels the scene's geometry implies, one
 * hash however often and wherever it is drawn, and every byte of memory back
 * afterwards.
 */
static void run_memfb_checks(const SuiteContext *context)
{
    uint64_t free_before = phys_available_bytes(context->allocator);
    MemFb tight;
    MemFb padded;

    bool created = memfb_create(context->allocator, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT,
                                GFX_SCENE_WIDTH * GFX_BYTES_PER_PIXEL, &tight) == MemFbOk;
    qemu_test_check("memfb_created", created);
    if (!created) {
        return;
    }

    gfx_scene_draw_primitives(&tight.surface);
    qemu_test_check("scene_probes", probe_scene(&tight.surface));

    char first[SHA256_HEX_SIZE];
    hex_of(&tight.surface, first);
    report_frame_hash("primitives", &tight.surface, first);

    /* Drawn again over something else, it must come out the same. */
    memset(tight.surface.pixels, 0x5A, gfx_surface_size(&tight.surface));
    gfx_scene_draw_primitives(&tight.surface);
    char again[SHA256_HEX_SIZE];
    hex_of(&tight.surface, again);
    qemu_test_check("hash_repeatable", strcmp(first, again) == 0);

    bool padded_created = memfb_create(context->allocator, GFX_SCENE_WIDTH, GFX_SCENE_HEIGHT,
                                       PADDED_PITCH, &padded) == MemFbOk;
    if (padded_created) {
        memset(padded.surface.pixels, 0xA5, gfx_surface_size(&padded.surface));
        gfx_scene_draw_primitives(&padded.surface);

        char padded_hex[SHA256_HEX_SIZE];
        hex_of(&padded.surface, padded_hex);
        qemu_test_check("hash_pitch_independent", strcmp(first, padded_hex) == 0);
        qemu_test_check("padding_untouched", padding_untouched(&padded.surface, 0xA5A5A5A5U));
        memfb_destroy(context->allocator, &padded);
    } else {
        qemu_test_check("hash_pitch_independent", false);
    }

    memfb_destroy(context->allocator, &tight);
    qemu_test_check("memfb_released", phys_available_bytes(context->allocator) == free_before);
}

/*
 * A device range mapped into the window is the device's bytes, is seen from a
 * process directory made before it was mapped, and goes away when unmapped,
 * leaving the window's tables in place (ADR-069).
 */
static void run_device_map_checks(const SuiteContext *context)
{
    DeviceMap *map = paging_device_map();
    VmSpace process;
    uint32_t va = 0;

    bool space = vm_space_create(&process, context->allocator, paging_kernel_space()) == VmOk;
    qemu_test_check("process_space_first", space);

    device_map_error_t mapped = device_map_map(map, VGA_TEXT_BASE, VGA_TEXT_SIZE, &va);
    qemu_test_check("device_mapped", mapped == DeviceMapOk && va == DEVICE_MAP_BASE);
    if (mapped != DeviceMapOk) {
        serial_write("DEBUG: device_map=");
        serial_write(device_map_error_name(mapped));
        serial_putc('\n');
        return;
    }

    volatile uint32_t *window = (volatile uint32_t *) (uintptr_t) (va + VGA_TEXT_SIZE - 4U);
    volatile uint32_t *direct = phys_to_virt(VGA_TEXT_BASE + VGA_TEXT_SIZE - 4U);
    *window = PATTERN;
    bool through_window = *direct == PATTERN;
    *direct = ~PATTERN;
    qemu_test_check("device_alias", through_window && *window == ~PATTERN);

    uint32_t pa = 0;
    uint32_t flags = 0;
    qemu_test_check("device_shared", space && vm_lookup(&process, va, &pa, &flags) &&
                                         pa == VGA_TEXT_BASE && (flags & VmPageUser) == 0);

    PhysRange kernel = boot_memory_kernel_range();
    uint32_t refused_va;
    qemu_test_check("device_ram_refused",
                    device_map_map(map, kernel.base, VM_PAGE_SIZE, &refused_va) == DeviceMapIsRam);

    qemu_test_check("device_unmapped",
                    device_map_unmap(map, va) == DeviceMapOk &&
                        !vm_lookup(paging_kernel_space(), va, NULL, NULL) &&
                        !vm_lookup(&process, va, NULL, NULL) &&
                        (vm_directory_flags(paging_kernel_space(), va) & VmPagePresent) != 0);

    if (space) {
        vm_space_destroy(&process);
    }
}

/*
 * Scene A on the framebuffer the loader set up: the same pixels read back
 * from video memory, and the same hash as on a memory surface, whatever pitch
 * and channel order the loader chose.
 */
static void run_lfb_checks(void)
{
    GfxSurface *screen = display_surface();

    qemu_test_check("display_present", screen != NULL);
    if (screen == NULL) {
        return;
    }

    bool scene_size = screen->width == GFX_SCENE_WIDTH && screen->height == GFX_SCENE_HEIGHT;
    qemu_test_check("display_scene_size", scene_size);
    if (!scene_size) {
        return;
    }

    gfx_scene_draw_primitives(screen);
    qemu_test_check("scene_probes", probe_scene(screen));

    char hex[SHA256_HEX_SIZE];
    hex_of(screen, hex);
    report_frame_hash("primitives", screen, hex);
}

static void discard_serial_input(void)
{
    while ((ioport_inb(COM1_LINE_STATUS) & LINE_STATUS_DATA_READY) != 0) {
        (void) ioport_inb(COM1_DATA);
    }
}

/*
 * The frame stays on the screen until the host has captured it (ADR-070).
 * The host answers on the serial line, which COM1's masked line leaves to be
 * polled, once per tick with interrupts on, so the wait loses no ticks
 * however long the host takes (ADR-079). A byte typed at a terminal does as
 * well.
 */
static void hold_for_capture(const char *scene)
{
    discard_serial_input();

    serial_write("GUI_FRAME_READY: scene=");
    serial_write(scene);
    serial_putc('\n');

    irq_window_enter();
    while ((ioport_inb(COM1_LINE_STATUS) & LINE_STATUS_DATA_READY) == 0) {
        cpu_halt();
    }
    irq_window_leave();

    discard_serial_input();
}

void gfx_suites_wait_for_capture(const char *scene)
{
    /* A display server has the whole frame on the screen first (ADR-402). */
    (void) display_flush();
    hold_for_capture(scene);
}

void gfx_suites_wait_for_capture_as_sent(const char *scene)
{
    (void) display_settle();
    hold_for_capture(scene);
}

/* Scene A on the framebuffer, held there while the host takes a screendump. */
static void run_screendump_checks(void)
{
    run_lfb_checks();

    if (display_surface() != NULL) {
        gfx_suites_wait_for_capture("primitives");
    }
}

/* On QEMU's direct path no framebuffer is set up, and the boot goes on. */
static void run_no_framebuffer_checks(const SuiteContext *context)
{
    qemu_test_check("display_absent", display_surface() == NULL);
    qemu_test_check("no_framebuffer_info", !context->boot_info->has_framebuffer);
}

/* The kernel's own pages of the card's memory, on the CPU that the test names for it (ADR-785). */
static void run_write_combined_check(void)
{
    const GfxSurface *screen = display_surface();
    uint32_t flags = 0;

    qemu_test_check(
        "display_write_combined",
        screen != NULL &&
            vm_lookup(paging_kernel_space(), (uint32_t) (uintptr_t) screen->pixels, NULL, &flags) &&
            (flags & VmPageWriteCombined) != 0);
}

bool gfx_suites_run(const char *name, const SuiteContext *context)
{
    if (strcmp(name, MEMFB_SUITE) == 0) {
        run_memfb_checks(context);
    } else if (strcmp(name, DEVICE_MAP_SUITE) == 0) {
        run_device_map_checks(context);
    } else if (strcmp(name, LFB_SUITE) == 0) {
        run_lfb_checks();
        run_write_combined_check();
    } else if (strcmp(name, SCREENDUMP_SUITE) == 0) {
        run_screendump_checks();
    } else if (strcmp(name, NO_FRAMEBUFFER_SUITE) == 0) {
        run_no_framebuffer_checks(context);
    } else {
        return false;
    }

    return true;
}

void gfx_suites_report_frame(const char *scene, const GfxSurface *surface)
{
    char hex[SHA256_HEX_SIZE];

    hex_of(surface, hex);
    report_frame_hash(scene, surface, hex);
}
