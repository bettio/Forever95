/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PAGING_H_
#define _PAGING_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "phys.h"
#include "vm.h"

#ifdef CONFIG_GUI
#include "device_map.h"
#endif

/**
 * @brief Build the kernel's page directory
 *
 * The kernel image is mapped where it runs, page by page, and physical memory
 * up to the top of usable RAM is mapped at PHYSMAP_BASE, both supervisor only
 * (ADR-051). Nothing else: page 0 stays unmapped so a null pointer faults,
 * and no other RAM is reachable at its own address.
 *
 * @param allocator Where the directory and its tables come from
 * @param kernel_image The kernel image's physical range
 * @return Whether every mapping could be made
 */
bool paging_build_kernel_space(PhysAllocator *allocator, PhysRange kernel_image);

/**
 * @brief Turn paging on, for good, with the kernel's directory
 *
 * From here on physical memory is reached through the direct map, and every
 * change that removes or weakens a mapping reloads CR3, the only TLB flush an
 * 80386 has (ADR-053).
 */
void paging_enable(void);

/**
 * @brief How much of the file-mapping window mappings may use, from its start
 *
 * As much as there is RAM, in whole page tables, and at most
 * VM_SHARED_VIEWS_SIZE: a mapping's pages are all in memory.
 */
uint32_t paging_shared_views_size(void);

/**
 * @brief Whether the table that covers an address of the window is made at boot
 *
 * The part mappings use has its tables, and so has the window's end, where
 * the shell's page is.
 */
bool paging_shared_views_has_table(uint32_t va);

/**
 * @brief The kernel's address space, whose kernel entries every other one shares
 */
VmSpace *paging_kernel_space(void);

#ifdef CONFIG_GUI
/**
 * @brief The window device memory is mapped into (ADR-069)
 */
DeviceMap *paging_device_map(void);
#endif

/**
 * @brief Load an address space into CR3
 *
 * Loading CR3 is also the flush, so nothing the previous space had cached
 * survives the switch.
 */
void paging_activate(VmSpace *space);

/**
 * @brief The address space CR3 holds
 */
VmSpace *paging_active_space(void);

#ifdef __cplusplus
}
#endif

#endif /* _PAGING_H_ */
