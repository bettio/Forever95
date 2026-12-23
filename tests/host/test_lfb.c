/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "lfb.h"
#include "physmap.h"

#define MIB (1024U * 1024U)
#define RAM_FRAMES 32U
#define RAM_SIZE (RAM_FRAMES * PHYS_FRAME_SIZE)

static uint8_t ram[RAM_SIZE] __attribute__((aligned(4096)));
static PhysAllocator allocator;
static VmSpace kernel;
static DeviceMap map;

/* What GRUB reports for QEMU's standard VGA at 640x480x32. */
static const BootFramebuffer qemu_vga = {
    .address = 0xFD000000U,
    .pitch = 2560,
    .width = 640,
    .height = 480,
    .bits_per_pixel = 32,
    .type = BootFramebufferRgb,
    .red_shift = 16,
    .red_bits = 8,
    .green_shift = 8,
    .green_bits = 8,
    .blue_shift = 0,
    .blue_bits = 8,
};

static void reset(void)
{
    PhysRange usable = {1 * MIB, RAM_SIZE};

    memset(ram, 0, sizeof(ram));
    physmap_set_offset((uintptr_t) ram - 1 * MIB);
    phys_init(&allocator);
    phys_add_usable_range(&allocator, usable);
    vm_space_init(&kernel, &allocator);
    device_map_init(&map, &kernel, &allocator, 0);
}

static const char *refusal(const BootFramebuffer *framebuffer)
{
    GfxSurface surface = {0};
    const char *reason = "accepted";

    reset();
    if (lfb_open(framebuffer, &map, &surface, &reason)) {
        return "accepted";
    }

    host_expect("a refusal maps nothing", !vm_lookup(&kernel, DEVICE_MAP_BASE, NULL, NULL));
    host_expect("a refusal writes no surface", surface.pixels == NULL);

    return reason;
}

static void test_qemu_vga(void)
{
    GfxSurface surface;
    const char *reason = NULL;
    uint32_t pa;

    reset();
    host_expect("opened", lfb_open(&qemu_vga, &map, &surface, &reason));
    host_expect("at the window", (uintptr_t) surface.pixels == DEVICE_MAP_BASE);
    host_expect("geometry", surface.width == 640 && surface.height == 480 && surface.pitch == 2560);
    host_expect_u32("packs as xrgb", gfx_surface_pack(&surface, GFX_RGB(1, 2, 3)), 0x00010203);
    host_expect("maps the framebuffer",
                vm_lookup(&kernel, DEVICE_MAP_BASE, &pa, NULL) && pa == 0xFD000000U);
    host_expect("to its last byte",
                vm_lookup(&kernel, DEVICE_MAP_BASE + 2560 * 480 - 1, &pa, NULL) &&
                    pa == 0xFD000000U + 2560 * 480 - 1);
}

static void test_loader_layouts(void)
{
    BootFramebuffer framebuffer = qemu_vga;
    GfxSurface surface;
    const char *reason = NULL;

    framebuffer.red_shift = 0;
    framebuffer.blue_shift = 16;
    reset();
    host_expect("bgr opened", lfb_open(&framebuffer, &map, &surface, &reason));
    host_expect_u32("packs as bgr", gfx_surface_pack(&surface, GFX_RGB(1, 2, 3)), 0x00030201);

    framebuffer = qemu_vga;
    framebuffer.pitch = 4096;
    reset();
    host_expect("wide pitch opened", lfb_open(&framebuffer, &map, &surface, &reason));
    host_expect_u32("pitch kept", surface.pitch, 4096);

    framebuffer = qemu_vga;
    framebuffer.address = 0xFD000100U;
    reset();
    host_expect("unaligned address opened", lfb_open(&framebuffer, &map, &surface, &reason));
    host_expect("offset kept", (uintptr_t) surface.pixels == DEVICE_MAP_BASE + 0x100U);
}

static void test_refusals(void)
{
    BootFramebuffer framebuffer = qemu_vga;

    framebuffer.type = BootFramebufferIndexed;
    host_expect_string("indexed", refusal(&framebuffer), "not_direct_rgb");

    framebuffer.type = BootFramebufferText;
    host_expect_string("ega text", refusal(&framebuffer), "not_direct_rgb");

    framebuffer = qemu_vga;
    framebuffer.bits_per_pixel = 24;
    host_expect_string("24 bpp", refusal(&framebuffer), "unsupported_depth");

    framebuffer = qemu_vga;
    framebuffer.bits_per_pixel = 16;
    host_expect_string("16 bpp", refusal(&framebuffer), "unsupported_depth");

    framebuffer = qemu_vga;
    framebuffer.red_bits = 0;
    host_expect_string("no red", refusal(&framebuffer), "bad_channel");

    framebuffer = qemu_vga;
    framebuffer.green_shift = 12;
    host_expect_string("overlapping", refusal(&framebuffer), "overlapping_channels");

    framebuffer = qemu_vga;
    framebuffer.pitch = 2556;
    host_expect_string("pitch short of the width", refusal(&framebuffer), "pitch_too_small");

    framebuffer = qemu_vga;
    framebuffer.pitch = 2562;
    host_expect_string("pitch between pixels", refusal(&framebuffer), "misaligned");

    framebuffer = qemu_vga;
    framebuffer.width = 0;
    host_expect_string("no width", refusal(&framebuffer), "empty");

    framebuffer = qemu_vga;
    framebuffer.height = 0x200000;
    host_expect_string("size past 4 GiB", refusal(&framebuffer), "too_large");

    framebuffer = qemu_vga;
    framebuffer.address = 0x1FD000000ULL;
    host_expect_string("above 4 GiB", refusal(&framebuffer), "beyond_address_space");

    framebuffer = qemu_vga;
    framebuffer.address = 0xFFF00000U;
    host_expect_string("running past 4 GiB", refusal(&framebuffer), "beyond_address_space");

    framebuffer = qemu_vga;
    framebuffer.address = 1 * MIB;
    host_expect_string("in RAM", refusal(&framebuffer), "is_ram");

    framebuffer = qemu_vga;
    framebuffer.width = 4096;
    framebuffer.height = 1024;
    framebuffer.pitch = 16384;
    host_expect_string("larger than the window", refusal(&framebuffer), "no_room");
}

void test_lfb(void)
{
    test_qemu_vga();
    test_loader_layouts();
    test_refusals();
}
