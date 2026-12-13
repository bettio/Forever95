/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _MULTIBOOT1_H_
#define _MULTIBOOT1_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "boot_info.h"

/** Value the bootloader leaves in EAX when it hands control to the kernel. */
#define MULTIBOOT1_BOOTLOADER_MAGIC 0x2BADB002

typedef enum
{
    Multiboot1Ok,
    Multiboot1BadMagic,
    Multiboot1NoInformation,
    Multiboot1NoMemoryMap,
    Multiboot1TooManyModules,
    Multiboot1ModuleLineTooLong
} multiboot1_result_t;

/* The longest command line multiboot1_command_line_fits() can tell fits. */
#define MULTIBOOT1_COMMAND_LINE_PROBE 256U

/**
 * @brief Check the magic value passed in EAX against the Multiboot v1 contract
 */
bool multiboot1_is_valid_magic(uint32_t magic);

/**
 * @brief Copy the kernel command line out of the Multiboot information block
 *
 * The block belongs to the bootloader and may be reclaimed, so the string is
 * copied into caller storage rather than referenced in place.
 *
 * @param info_addr Physical address the bootloader passed in EBX
 * @param[out] out Receives the NUL-terminated command line, empty when absent
 * @param out_size Capacity of out in bytes, must be at least 1
 * @return true when a command line was present and fully copied
 */
bool multiboot1_copy_command_line(uint32_t info_addr, char out[], size_t out_size);

/**
 * @brief Whether the kernel command line fits a buffer whole, its NUL included
 *
 * @param info_addr Physical address the bootloader passed in EBX
 * @param size The buffer's size, at most MULTIBOOT1_COMMAND_LINE_PROBE
 * @return true too when there is no command line
 */
bool multiboot1_command_line_fits(uint32_t info_addr, size_t size);

/**
 * @brief Convert the Multiboot handover into kernel-owned boot information
 *
 * Regions and modules beyond the fixed capacities are dropped rather than
 * treated as an error; the kernel needs far fewer than it reserves room for.
 *
 * @param magic Value the bootloader passed in EAX
 * @param info_addr Physical address the bootloader passed in EBX
 * @param[out] out Receives the collected information, zeroed first
 * @return Multiboot1Ok, or the reason the handover was unusable
 */
multiboot1_result_t multiboot1_read_boot_info(uint32_t magic, uint32_t info_addr, BootInfo *out);

#ifdef __cplusplus
}
#endif

#endif /* _MULTIBOOT1_H_ */
