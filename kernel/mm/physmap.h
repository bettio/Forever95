/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PHYSMAP_H_
#define _PHYSMAP_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * The supervisor direct map of physical memory: physical address p is at
 * PHYSMAP_BASE + p once paging is on. It covers at most 512 MiB, which is the
 * RAM the kernel supports (protected-runtime spec §5.5, ADR-052), and the
 * 512 MiB above it stay reserved kernel address space.
 */
#define PHYSMAP_BASE 0xC0000000U
#define PHYSMAP_SIZE 0x20000000U
#define PHYSMAP_LIMIT (PHYSMAP_BASE + PHYSMAP_SIZE)

/**
 * @brief Reach physical memory from the kernel
 *
 * The only way a physical address becomes a pointer (ADR-051). Before paging
 * is enabled this is the address itself.
 *
 * @param address A physical address below PHYSMAP_SIZE
 * @return Where the kernel sees that byte
 */
void *phys_to_virt(uint32_t address);

/**
 * @brief The physical address behind a pointer phys_to_virt returned
 */
uint32_t virt_to_phys_kernel_direct(const void *pointer);

/**
 * @brief Move the window phys_to_virt looks through
 *
 * Called once, when paging is enabled, with PHYSMAP_BASE. A host test passes
 * the address of the buffer standing in for physical memory.
 */
void physmap_set_offset(uintptr_t offset);

#ifdef __cplusplus
}
#endif

#endif /* _PHYSMAP_H_ */
