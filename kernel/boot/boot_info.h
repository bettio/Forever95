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

#include "phys.h"

#define BOOT_INFO_MEMORY_REGIONS_CAPACITY 32
/*
 * The program, its input, and up to PE_MAX_IMPORT_DLLS libraries with room to
 * spare. The name is the whole module command line, which on QEMU's direct
 * path starts with a host path that can be long (ADR-042).
 */
#define BOOT_INFO_MODULES_CAPACITY 16
#define BOOT_MODULE_NAME_SIZE 256

/* The information block, the memory map buffer and the module table. */
#define BOOT_INFO_BOOTLOADER_RANGES_CAPACITY 4

/** File name the application module is expected to carry. */
#define BOOT_APPLICATION_MODULE_NAME "APP.EXE"
#define BOOT_INPUT_MODULE_NAME "STDIN.TXT"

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
 *
 * bootloader_ranges is the exception in spirit: it does not point at that
 * memory, it records where it was, so the physical range manager can keep the
 * allocator away from storage the bootloader still owns.
 */
typedef struct
{
    MemoryRegion memory_regions[BOOT_INFO_MEMORY_REGIONS_CAPACITY];
    BootModule modules[BOOT_INFO_MODULES_CAPACITY];
    PhysRange bootloader_ranges[BOOT_INFO_BOOTLOADER_RANGES_CAPACITY];
    size_t memory_regions_len;
    size_t modules_len;
    size_t bootloader_ranges_len;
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
 * than after the file. With several modules, the one named
 * BOOT_APPLICATION_MODULE_NAME wins, as boot_info_find_module decides it.
 *
 * @param info Boot information to search
 * @return The application module, or NULL when there is none
 */
const BootModule *boot_info_find_application(const BootInfo *info);

/**
 * @brief Locate a module by the file name it was given
 *
 * A module is called name when any word of its command line has name as its
 * file name, ignoring ASCII case. GRUB passes only what grub.cfg wrote after
 * the file, while QEMU's direct path passes the host path first and anything
 * given after it second, so a name that has to work on both boot paths is
 * written as a word of its own.
 *
 * @param info Boot information to search
 * @param name File name to look for, without a directory
 * @return The first module called name, or NULL when there is none
 */
const BootModule *boot_info_find_module(const BootInfo *info, const char *name);

#ifdef __cplusplus
}
#endif

#endif /* _BOOT_INFO_H_ */
