/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "frames.h"

#include "libk.h"
#include "physmap.h"

phys_error_t frame_alloc(PhysAllocator *allocator, uint32_t *out)
{
    PhysRange frame;
    phys_error_t error =
        phys_allocate_aligned_range(allocator, PHYS_FRAME_SIZE, PHYS_FRAME_SIZE, &frame);
    if (error != PhysOk) {
        return error;
    }

    memset(phys_to_virt(frame.base), 0, PHYS_FRAME_SIZE);
    *out = frame.base;

    return PhysOk;
}

void frame_free(PhysAllocator *allocator, uint32_t frame)
{
    PhysRange range = {frame, PHYS_FRAME_SIZE};

    phys_release_range(allocator, range);
}

size_t frame_free_count(const PhysAllocator *allocator)
{
    return phys_free_frames(allocator);
}
