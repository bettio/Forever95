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

/** Value the bootloader leaves in EAX when it hands control to the kernel. */
#define MULTIBOOT1_BOOTLOADER_MAGIC 0x2BADB002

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

#ifdef __cplusplus
}
#endif

#endif /* _MULTIBOOT1_H_ */
