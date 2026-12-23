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

static uint64_t whole_frames(size_t bytes)
{
    return ((uint64_t) bytes + PHYS_FRAME_SIZE - 1U) & ~(uint64_t) (PHYS_FRAME_SIZE - 1U);
}

void *frame_table_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *allocator)
{
    void *table = NULL;

    if (bytes != 0) {
        uint64_t size = whole_frames(bytes);
        PhysRange taken;

        if (size > UINT32_MAX || phys_allocate_aligned_range(allocator, (uint32_t) size,
                                                             PHYS_FRAME_SIZE, &taken) != PhysOk) {
            return NULL;
        }
        table = phys_to_virt(taken.base);
        memset(table, 0, taken.size);
        if (old != NULL) {
            memcpy(table, old, old_bytes);
        }
        *size_out = taken.size;
    }
    if (old != NULL) {
        PhysRange given = {virt_to_phys_kernel_direct(old), (uint32_t) whole_frames(old_bytes)};

        (void) phys_release_range(allocator, given);
    }

    return table;
}

size_t frame_free_count(const PhysAllocator *allocator)
{
    return phys_free_frames(allocator);
}
