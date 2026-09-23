/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "memfb.h"

#include "irq.h"
#include "libk.h"
#include "physmap.h"

#define PAGE_SIZE 0x1000U

memfb_result_t memfb_create(PhysAllocator *allocator, uint32_t width, uint32_t height,
                            uint32_t pitch, MemFb *out)
{
    if (gfx_surface_check_layout(width, height, pitch, gfx_format_xrgb8888()) != GfxSurfaceOk) {
        return MemFbBadLayout;
    }

    PhysRange range;
    if (phys_allocate_aligned_range(allocator, pitch * height, PAGE_SIZE, &range) != PhysOk) {
        return MemFbNoMemory;
    }

    uint8_t *pixels = phys_to_virt(range.base);
    irq_window_enter();
    memset(pixels, 0, range.size);
    irq_window_leave();

    gfx_surface_init(&out->surface, pixels, width, height, pitch, gfx_format_xrgb8888());
    out->range = range;

    return MemFbOk;
}

void memfb_destroy(PhysAllocator *allocator, MemFb *memfb)
{
    phys_release_range(allocator, memfb->range);
    memfb->range.size = 0;
    memfb->surface.pixels = NULL;
}
