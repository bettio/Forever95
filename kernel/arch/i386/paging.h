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
 * @brief The kernel's address space, whose kernel entries every other one shares
 */
VmSpace *paging_kernel_space(void);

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

/**
 * @brief Make a range the program uses reachable at its own address
 *
 * A Win32 address is still the physical address it was placed at, and it is
 * mapped there explicitly, one range at a time, in the address space that is
 * loaded, rather than by mapping all of RAM (ADR-051). Supervisor, because the
 * program still runs at CPL 0.
 *
 * @param range A page-aligned physical range; its size is rounded up to a page
 * @return Whether every page could be mapped; nothing stays mapped if not
 */
bool paging_map_win32(PhysRange range);

/**
 * @brief Remove what paging_map_win32 mapped, skipping pages it did not
 */
void paging_unmap_win32(PhysRange range);

#ifdef __cplusplus
}
#endif

#endif /* _PAGING_H_ */
