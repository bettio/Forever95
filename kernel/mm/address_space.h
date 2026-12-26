/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ADDRESS_SPACE_H_
#define _ADDRESS_SPACE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"
#include "regions.h"
#include "vm.h"

/*
 * A process's private arena: the region map that decides what each address
 * is, the page tables that make it so, and the allocator committed pages take
 * their frames from. The map is the only record of which frames the process
 * owns, and every committed page has exactly one (ADR-054).
 */
typedef struct
{
    PhysAllocator *allocator;
    VmSpace vm;
    RegionMap regions;
    /*
     * Counts the changes that drop pages' marks or their frames: a page's
     * flags rewritten, pages decommitted or released. A DIB section read in
     * before a change cannot trust its pages' dirty marks after it (ADR-253).
     */
    uint32_t changes;
} AddressSpace;

/**
 * @brief Create an empty private arena, [VM_USER_BASE, VM_SHARED_BASE)
 *
 * @param kernel The space whose kernel entries it shares
 * @return Whether there was a frame for its directory
 */
bool address_space_create(AddressSpace *space, PhysAllocator *allocator, const VmSpace *kernel);

/**
 * @brief Release every region, freeing every committed frame, then the tables
 *
 * The space must not be the one loaded in CR3.
 *
 * @return How many pages were still mapped once every region was gone, which
 *         is zero unless something mapped a page the map does not know about
 */
size_t address_space_destroy(AddressSpace *space);

/**
 * @brief Reserve addresses, as regions_reserve
 */
regions_error_t address_space_reserve(AddressSpace *space, uint32_t address, uint32_t size,
                                      region_kind_t kind, uint32_t protection, uint32_t *base_out);

/**
 * @brief Commit pages inside one region, each backed by a frame of its own
 *
 * New pages get zeroed frames. Pages already committed keep theirs. Every page
 * of the span ends with page_flags and is recorded with protection.
 *
 * @param protection The Win32 protection, recorded for the pages
 * @param page_flags The vm_page_flag_t bits that enforce it
 * @return RegionsOk, or as regions_commit; a refused commit leaves no new page
 *         mapped and no frame taken
 */
regions_error_t address_space_commit(AddressSpace *space, uint32_t address, uint32_t size,
                                     uint32_t protection, uint32_t page_flags);

/**
 * @brief Change the protection of committed pages, keeping their frames
 *
 * @param protection The Win32 protection, recorded for the pages
 * @param page_flags The vm_page_flag_t bits that enforce it
 * @param[out] old_out Receives the protection the first page had
 * @return RegionsOk, or as regions_protect; nothing changes on failure
 */
regions_error_t address_space_protect(AddressSpace *space, uint32_t address, uint32_t size,
                                      uint32_t protection, uint32_t page_flags, uint32_t *old_out);

/**
 * @brief Decommit pages, unmapping them and freeing their frames
 */
regions_error_t address_space_decommit(AddressSpace *space, uint32_t address, uint32_t size);

/**
 * @brief Release a whole region, unmapping and freeing whatever of it was committed
 *
 * A shared region's pages are unmapped and their frames left to their owner.
 */
regions_error_t address_space_release(AddressSpace *space, uint32_t base);

/**
 * @brief Map frames the space does not own at an address, as a region of their own
 *
 * The region is RegionShared: committed as far as the map can tell, so nothing
 * counts its pages as mapped behind its back, and released, or destroyed with
 * the space, without its frames. The address must start a reservation: it is
 * on the REGIONS_GRANULARITY boundary, and nothing else is there.
 *
 * @param frames The physical address of the first frame; the rest follow it
 * @param protection The Win32 protection, recorded for the pages
 * @param page_flags The vm_page_flag_t bits that enforce it
 * @return RegionsOk, or why nothing was mapped
 */
regions_error_t address_space_share(AddressSpace *space, uint32_t address, uint32_t size,
                                    uint32_t frames, uint32_t protection, uint32_t page_flags);

/**
 * @brief Share frames where they fit: address_space_share at a base the map chooses
 *
 * For frames a program and another owner both reach, such as an exclusive
 * program's screen buffers (ADR-415), whose place in the program's space is not
 * the kernel's to fix.
 *
 * @param[out] base_out Receives where the frames are mapped
 * @return RegionsOk, or why nothing was mapped (RegionsNoMemory when nothing fits)
 */
regions_error_t address_space_share_anywhere(AddressSpace *space, uint32_t size, uint32_t frames,
                                             uint32_t protection, uint32_t page_flags,
                                             uint32_t *base_out);

#ifdef __cplusplus
}
#endif

#endif /* _ADDRESS_SPACE_H_ */
