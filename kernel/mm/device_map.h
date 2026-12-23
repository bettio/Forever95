/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DEVICE_MAP_H_
#define _DEVICE_MAP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "phys.h"
#include "vm.h"

/*
 * Where the kernel reaches device memory that is not RAM, such as a
 * framebuffer the bootloader set up (ADR-069). The direct map covers RAM only
 * and a device can sit anywhere in the 4 GiB, so each device range is mapped
 * on request into a fixed window of kernel address space, the next one above
 * the kernel stacks.
 *
 * The window's page tables are made once, before any process directory
 * exists, so every directory shares them and a mapping made later is seen
 * from all of them. Nothing ever frees those tables.
 *
 * Pages are mapped supervisor read-write, and write combined where the CPU
 * can (ADR-785): what is mapped here is a card's memory, not its registers.
 */

#define DEVICE_MAP_BASE 0xE0400000U
#define DEVICE_MAP_SIZE 0x00800000U

/* How many ranges can be mapped at once. */
#define DEVICE_MAP_SLOTS 8U

_Static_assert(DEVICE_MAP_BASE >= VM_KERNEL_STACKS_BASE + VM_KERNEL_STACKS_SIZE,
               "the window starts above the kernel stacks");
_Static_assert((DEVICE_MAP_BASE & 0x3FFFFFU) == 0 && (DEVICE_MAP_SIZE & 0x3FFFFFU) == 0,
               "the window is whole page tables");

typedef enum
{
    DeviceMapOk,
    DeviceMapNoMemory,
    DeviceMapEmpty,
    DeviceMapBeyondAddressSpace,
    DeviceMapIsRam,
    DeviceMapNoRoom,
    DeviceMapNotMapped
} device_map_error_t;

typedef struct
{
    uint32_t va;
    uint32_t pa;
    uint32_t size;
} DeviceMapping;

typedef struct
{
    VmSpace *space;
    const PhysAllocator *ram;
    uint32_t page_flags;
    DeviceMapping slots[DEVICE_MAP_SLOTS];
} DeviceMap;

/**
 * @brief Create the window's page tables in the kernel space
 *
 * Must run before any process space is created.
 *
 * @param ram The RAM a mapping must stay clear of
 * @param page_flags What every page is mapped with besides being writable
 */
device_map_error_t device_map_init(DeviceMap *map, VmSpace *kernel, const PhysAllocator *ram,
                                   uint32_t page_flags);

/**
 * @brief Map a device range into the window
 *
 * The range is placed at the lowest free address that fits, whole pages
 * around it.
 *
 * @param address The first byte; the high half must be zero
 * @param size Bytes, not zero
 * @param[out] va_out Where the first byte is seen
 * @return DeviceMapOk, or why nothing was mapped
 */
device_map_error_t device_map_map(DeviceMap *map, uint64_t address, uint32_t size,
                                  uint32_t *va_out);

/**
 * @brief Unmap a range device_map_map mapped
 *
 * @param va What device_map_map returned
 */
device_map_error_t device_map_unmap(DeviceMap *map, uint32_t va);

/**
 * @brief A short reason for a failure, for a serial diagnostic
 */
const char *device_map_error_name(device_map_error_t error);

#ifdef __cplusplus
}
#endif

#endif /* _DEVICE_MAP_H_ */
