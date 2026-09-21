/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _BOOT_MEMORY_H_
#define _BOOT_MEMORY_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "boot_info.h"
#include "phys.h"

/**
 * @brief Build the physical range manager from the boot handover
 *
 * Every available region of the memory map becomes usable memory, and
 * everything the kernel or the bootloader already owns is reserved out of it:
 * the kernel image, its stack, the structures the handover was read from and
 * the boot modules.
 *
 * @param[out] allocator Receives the populated allocator, emptied first
 * @param info Boot information to derive the reservations from
 * @return PhysOk, or the first reservation failure
 */
phys_error_t boot_memory_init(PhysAllocator *allocator, const BootInfo *info);

/**
 * @brief How much available RAM lies above what the kernel supports
 *
 * @param info Boot information holding the memory map
 * @return The ignored memory in KiB, which is zero on a machine within the cap
 */
uint32_t boot_memory_ignored_kib(const BootInfo *info);

/**
 * @brief The range the linker placed the kernel image in
 */
PhysRange boot_memory_kernel_range(void);

/**
 * @brief The range of the kernel stack, which lies inside the kernel image
 */
PhysRange boot_memory_stack_range(void);

#ifdef __cplusplus
}
#endif

#endif /* _BOOT_MEMORY_H_ */
