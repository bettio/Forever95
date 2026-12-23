/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "device_map.h"

#define PAGE_MASK (VM_PAGE_SIZE - 1U)
#define TABLE_SPAN 0x00400000U

device_map_error_t device_map_init(DeviceMap *map, VmSpace *kernel, const PhysAllocator *ram,
                                   uint32_t page_flags)
{
    map->space = kernel;
    map->ram = ram;
    map->page_flags = page_flags;

    for (uint32_t i = 0; i < DEVICE_MAP_SLOTS; i++) {
        map->slots[i].size = 0;
    }

    for (uint32_t va = DEVICE_MAP_BASE; va - DEVICE_MAP_BASE < DEVICE_MAP_SIZE; va += TABLE_SPAN) {
        if (vm_add_table(kernel, va) != VmOk) {
            return DeviceMapNoMemory;
        }
    }

    return DeviceMapOk;
}

static bool overlaps_ram(const PhysAllocator *ram, uint32_t base, uint32_t size)
{
    for (size_t i = 0; i < ram->usable_len; i++) {
        uint64_t start = ram->usable[i].base;
        uint64_t end = range_end(ram->usable[i]);

        if ((uint64_t) base < end && start < (uint64_t) base + size) {
            return true;
        }
    }

    return false;
}

/* The lowest address with size free bytes above it, or 0 when none. */
static uint32_t lowest_fit(const DeviceMap *map, uint32_t size)
{
    uint32_t candidate = DEVICE_MAP_BASE;

    for (;;) {
        if (size > DEVICE_MAP_SIZE - (candidate - DEVICE_MAP_BASE)) {
            return 0;
        }

        bool moved = false;
        for (uint32_t i = 0; i < DEVICE_MAP_SLOTS; i++) {
            const DeviceMapping *slot = &map->slots[i];

            if (slot->size != 0 && candidate < slot->va + slot->size &&
                slot->va < candidate + size) {
                candidate = slot->va + slot->size;
                moved = true;
            }
        }

        if (!moved) {
            return candidate;
        }
    }
}

static void unmap_pages(DeviceMap *map, uint32_t va, uint32_t size)
{
    for (uint32_t offset = 0; offset < size; offset += VM_PAGE_SIZE) {
        vm_unmap_page(map->space, va + offset, NULL);
    }
}

device_map_error_t device_map_map(DeviceMap *map, uint64_t address, uint32_t size, uint32_t *va_out)
{
    if (size == 0) {
        return DeviceMapEmpty;
    }

    if (address > UINT32_MAX || size - 1U > UINT32_MAX - (uint32_t) address) {
        return DeviceMapBeyondAddressSpace;
    }

    uint32_t first = (uint32_t) address & ~PAGE_MASK;
    uint32_t offset = (uint32_t) address - first;

    /* Whole pages, up to and including the one holding the last byte. */
    uint32_t span = ((offset + size - 1U) & ~PAGE_MASK) + VM_PAGE_SIZE;

    if (overlaps_ram(map->ram, (uint32_t) address, size)) {
        return DeviceMapIsRam;
    }

    DeviceMapping *slot = NULL;
    for (uint32_t i = 0; i < DEVICE_MAP_SLOTS && slot == NULL; i++) {
        if (map->slots[i].size == 0) {
            slot = &map->slots[i];
        }
    }

    uint32_t va = span <= DEVICE_MAP_SIZE ? lowest_fit(map, span) : 0;
    if (slot == NULL || va == 0) {
        return DeviceMapNoRoom;
    }

    for (uint32_t done = 0; done < span; done += VM_PAGE_SIZE) {
        if (vm_map_page(map->space, va + done, first + done, VmPageWritable | map->page_flags) !=
            VmOk) {
            unmap_pages(map, va, done);
            return DeviceMapNoMemory;
        }
    }

    slot->va = va;
    slot->pa = first;
    slot->size = span;
    *va_out = va + offset;

    return DeviceMapOk;
}

device_map_error_t device_map_unmap(DeviceMap *map, uint32_t va)
{
    for (uint32_t i = 0; i < DEVICE_MAP_SLOTS; i++) {
        DeviceMapping *slot = &map->slots[i];

        if (slot->size != 0 && va >= slot->va && va - slot->va < VM_PAGE_SIZE) {
            unmap_pages(map, slot->va, slot->size);
            slot->size = 0;
            return DeviceMapOk;
        }
    }

    return DeviceMapNotMapped;
}

const char *device_map_error_name(device_map_error_t error)
{
    switch (error) {
    case DeviceMapOk:
        return "ok";
    case DeviceMapNoMemory:
        return "no_memory";
    case DeviceMapEmpty:
        return "empty";
    case DeviceMapBeyondAddressSpace:
        return "beyond_address_space";
    case DeviceMapIsRam:
        return "is_ram";
    case DeviceMapNoRoom:
        return "no_room";
    case DeviceMapNotMapped:
        return "not_mapped";
    }

    return "unknown";
}
