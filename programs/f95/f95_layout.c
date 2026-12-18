/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "f95_layout.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

/* Rounds up to a page; false when that passes the 32-bit space. */
static bool page_up(uint32_t value, uint32_t *out)
{
    uint32_t rounded = (value + (F95_LAYOUT_PAGE - 1)) & ~(F95_LAYOUT_PAGE - 1);

    if (rounded < value) {
        return false;
    }
    *out = rounded;

    return true;
}

bool f95_layout_place(const F95Kernel *kernel, const uint32_t *sizes, uint32_t count,
                      F95Layout *out)
{
    uint32_t next;

    if (kernel->segments_len == 0) {
        return false;
    }

    const F95Segment *last = &kernel->segments[kernel->segments_len - 1];

    out->base = kernel->segments[0].address;
    out->kernel_end = last->address + last->memory_size;
    out->modules_len = 0;
    out->end = out->kernel_end;

    if (!page_up(out->kernel_end, &next)) {
        return false;
    }
    for (uint32_t i = 0; i < count; i++) {
        uint32_t end = next + sizes[i];

        if (end < next) {
            return false;
        }
        out->module_start[i] = next;
        out->module_end[i] = end;
        out->modules_len++;
        out->end = end;
        if (!page_up(end, &next)) {
            return false;
        }
    }

    return true;
}

bool f95_layout_staging(const F95Layout *layout, uint32_t free_start, uint32_t free_end,
                        uint32_t *staging)
{
    uint32_t start = free_start > layout->end ? free_start : layout->end;
    uint32_t span = layout->end - layout->base;

    *staging = 0;
    if (!page_up(start, &start) || start + span < start) {
        return false;
    }
    *staging = start;

    return start + span <= free_end;
}

/* The end of a region below 4 GiB, clamped to it; 0 for one that starts above. */
static uint32_t region_end(const F95Region *region)
{
    if (region->base_high != 0) {
        return 0;
    }

    uint32_t end = region->base_low + region->length_low;

    if (region->length_high != 0 || end < region->base_low) {
        return 0xFFFFFFFFU;
    }

    return end;
}

bool f95_layout_available(const F95Region *regions, uint32_t count, uint32_t start, uint32_t end)
{
    uint32_t covered = start;

    while (covered < end) {
        uint32_t reach = covered;

        for (uint32_t i = 0; i < count; i++) {
            const F95Region *region = &regions[i];
            uint32_t region_last = region_end(region);

            if (region->type == F95_REGION_AVAILABLE && region->base_high == 0 &&
                region->base_low <= covered && region_last > reach) {
                reach = region_last;
            }
        }
        if (reach == covered) {
            return false;
        }
        covered = reach;
    }

    return true;
}

static uint32_t sized_region(F95Region *region, uint32_t base, uint32_t length)
{
    if (length == 0) {
        return 0;
    }
    region->base_low = base;
    region->base_high = 0;
    region->length_low = length;
    region->length_high = 0;
    region->type = F95_REGION_AVAILABLE;

    return 1;
}

uint32_t f95_layout_sized_regions(uint32_t conventional_kb, uint32_t below_16m_kb,
                                  uint32_t above_16m_blocks, F95Region *regions)
{
    uint32_t count = 0;

    count += sized_region(&regions[count], 0, conventional_kb * 1024U);
    count += sized_region(&regions[count], 0x100000U, below_16m_kb * 1024U);
    /* Below 4 GB, where the regions end. */
    if (above_16m_blocks > 0xFEFFU) {
        above_16m_blocks = 0xFEFFU;
    }
    count += sized_region(&regions[count], 0x1000000U, above_16m_blocks * 0x10000U);

    return count;
}
