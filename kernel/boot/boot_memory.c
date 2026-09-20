/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "boot_memory.h"

/* Laid down by the linker script and by boot.S respectively. */
extern uint8_t kernel_image_start[];
extern uint8_t kernel_image_end[];
extern uint8_t kernel_stack_bottom[];
extern uint8_t kernel_stack_top[];

static PhysRange range_between(const uint8_t *start, const uint8_t *end)
{
    PhysRange range;
    range.base = (uint32_t) (uintptr_t) start;
    range.size = (uint32_t) (uintptr_t) (end - start);

    return range;
}

PhysRange boot_memory_kernel_range(void)
{
    return range_between(kernel_image_start, kernel_image_end);
}

PhysRange boot_memory_stack_range(void)
{
    return range_between(kernel_stack_bottom, kernel_stack_top);
}

phys_error_t boot_memory_init(PhysAllocator *allocator, const BootInfo *info)
{
    phys_init(allocator);

    for (size_t i = 0; i < info->memory_regions_len; i++) {
        const MemoryRegion *region = &info->memory_regions[i];

        if (region->type != MemoryRegionAvailable) {
            continue;
        }

        /*
         * Regions above the 32-bit address space cannot be identity mapped
         * with paging disabled, so they are clipped away rather than
         * truncated into something that looks usable.
         */
        uint64_t base = region->base;
        uint64_t length = region->length;

        if (base >= PHYS_MAXIMUM_ADDRESS) {
            continue;
        }
        if (base + length > PHYS_MAXIMUM_ADDRESS) {
            length = PHYS_MAXIMUM_ADDRESS - base;
        }

        PhysRange usable;
        usable.base = (uint32_t) base;
        usable.size = (uint32_t) length;

        phys_error_t error = phys_add_usable_range(allocator, usable);
        if (error != PhysOk && error != PhysNotManaged) {
            return error;
        }
    }

    /*
     * The kernel is the one range nothing may already hold, so it is the only
     * exclusive reservation here and a conflict means the memory map itself
     * disagrees with where the kernel was loaded.
     */
    phys_error_t error =
        phys_reserve_range(allocator, boot_memory_kernel_range(), PhysReserveExclusive);
    if (error != PhysOk && error != PhysNotManaged) {
        return error;
    }

    /*
     * The stack is inside the kernel image and the bootloader's structures may
     * abut or overlap one another, so the rest is claimed. Demanding
     * exclusivity would reject a perfectly correct boot.
     */
    error = phys_reserve_range(allocator, boot_memory_stack_range(), PhysReserveClaim);
    if (error != PhysOk && error != PhysNotManaged) {
        return error;
    }

    for (size_t i = 0; i < info->bootloader_ranges_len; i++) {
        error = phys_reserve_range(allocator, info->bootloader_ranges[i], PhysReserveClaim);
        if (error != PhysOk && error != PhysNotManaged) {
            return error;
        }
    }

    /* Module bytes stay reserved until the PE loader has finished with them. */
    for (size_t i = 0; i < info->modules_len; i++) {
        PhysRange module;
        module.base = info->modules[i].start;
        module.size = boot_module_size(&info->modules[i]);

        if (module.size == 0) {
            continue;
        }

        error = phys_reserve_range(allocator, module, PhysReserveClaim);
        if (error != PhysOk && error != PhysNotManaged) {
            return error;
        }
    }

    return PhysOk;
}
