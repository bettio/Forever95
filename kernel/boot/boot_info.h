/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BOOT_INFO_H_
#define _BOOT_INFO_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#define BOOT_INFO_MEMORY_REGIONS_CAPACITY 32
#define BOOT_INFO_MODULES_CAPACITY 8
#define BOOT_MODULE_NAME_SIZE 64

/** File name the application module is expected to carry. */
#define BOOT_APPLICATION_MODULE_NAME "APP.EXE"

typedef enum
{
    MemoryRegionAvailable,
    MemoryRegionReserved
} memory_region_type_t;

typedef struct
{
    uint64_t base;
    uint64_t length;
    memory_region_type_t type;
} MemoryRegion;

typedef struct
{
    uint32_t start;
    uint32_t end;
    char name[BOOT_MODULE_NAME_SIZE];
} BootModule;

/*
 * Everything the kernel keeps from the handover, in a form that outlives the
 * bootloader's own structures. Nothing here points into bootloader memory,
 * because that memory may be reclaimed.
 */
typedef struct
{
    MemoryRegion memory_regions[BOOT_INFO_MEMORY_REGIONS_CAPACITY];
    BootModule modules[BOOT_INFO_MODULES_CAPACITY];
    size_t memory_regions_len;
    size_t modules_len;
    bool has_memory_map;
} BootInfo;

/**
 * @brief Number of bytes the module occupies
 */
uint32_t boot_module_size(const BootModule *module);

/**
 * @brief Locate the module holding the Windows application image
 *
 * A single module is taken to be the application whatever it is called, since
 * QEMU's direct Multiboot path names the module after its host path rather
 * than after the file. With several modules, the one whose file name matches
 * BOOT_APPLICATION_MODULE_NAME wins; the comparison ignores ASCII case.
 *
 * @param info Boot information to search
 * @return The application module, or NULL when there is none
 */
const BootModule *boot_info_find_application(const BootInfo *info);

#ifdef __cplusplus
}
#endif

#endif /* _BOOT_INFO_H_ */
