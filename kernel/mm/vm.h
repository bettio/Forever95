/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VM_H_
#define _VM_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "phys.h"

#define VM_PAGE_SIZE 0x1000U

/*
 * The arena user pages may live in: nothing below 4 MiB, so null and
 * near-null pointers always fault, and nothing in the system arena from
 * 0xC0000000 up (protected-runtime ABI §2).
 */
#define VM_USER_BASE 0x00400000U
#define VM_USER_LIMIT 0xC0000000U

/*
 * Where the shared arena starts, and the part at its top kept for Forever95's
 * own system DLLs (protected-runtime ABI §2).
 */
#define VM_SHARED_BASE 0x80000000U
#define VM_SYSTEM_DLL_BASE 0xBFE00000U

/*
 * The x86 page table entry bits. Present is implied by every mapping and is
 * listed for lookups; nothing sets Accessed or Dirty on purpose.
 */
typedef enum
{
    VmPagePresent = 0x001,
    VmPageWritable = 0x002,
    VmPageUser = 0x004
} vm_page_flag_t;

typedef enum
{
    VmOk,
    VmNoMemory,
    VmMisaligned,
    VmOutsideUserArena,
    VmAlreadyMapped,
    VmNotMapped
} vm_error_t;

/*
 * One page directory and the frames its tables come from. The directory and
 * every table are reached through phys_to_virt, never through a mapping of
 * their own, so the same code builds a space before paging is enabled and
 * edits it afterwards.
 */
typedef struct
{
    PhysAllocator *allocator;
    uint32_t directory;
    /*
     * Called after a present entry has been removed or weakened. Left NULL
     * for a space that is not loaded in CR3.
     */
    void (*invalidate)(void);
} VmSpace;

/**
 * @brief Create an empty address space
 *
 * @param[out] space Receives the space, with a zeroed directory
 * @param allocator Where its directory and tables are taken from
 * @return VmOk, or VmNoMemory
 */
vm_error_t vm_space_init(VmSpace *space, PhysAllocator *allocator);

/**
 * @brief Map one page
 *
 * @param space The address space
 * @param va Page-aligned virtual address
 * @param pa Page-aligned physical address
 * @param flags VmPageWritable and VmPageUser as wanted; present is implied
 * @return VmOk, or why the page could not be mapped; nothing changes on failure
 */
vm_error_t vm_map_page(VmSpace *space, uint32_t va, uint32_t pa, uint32_t flags);

/**
 * @brief Remove one page's mapping, freeing its table once the table is empty
 *
 * @param space The address space
 * @param va Page-aligned virtual address
 * @param[out] old_pa Receives the physical page that was mapped; may be NULL
 * @return VmOk, or VmNotMapped
 */
vm_error_t vm_unmap_page(VmSpace *space, uint32_t va, uint32_t *old_pa);

/**
 * @brief Change a mapped page's access, keeping its frame
 */
vm_error_t vm_protect_page(VmSpace *space, uint32_t va, uint32_t flags);

/**
 * @brief Where a page is mapped, and how
 *
 * @param space The address space
 * @param va Any virtual address; the page containing it is looked up
 * @param[out] pa Receives the physical address of that byte; may be NULL
 * @param[out] flags Receives the entry's vm_page_flag_t bits; may be NULL
 * @return Whether the page is present
 */
bool vm_lookup(const VmSpace *space, uint32_t va, uint32_t *pa, uint32_t *flags);

/**
 * @brief The flags of the directory entry covering an address
 *
 * @return The entry's vm_page_flag_t bits, zero when it has no table
 */
uint32_t vm_directory_flags(const VmSpace *space, uint32_t va);

/**
 * @brief Name the arena an address belongs to, for a fault report
 *
 * @return "null", "low", "private", "shared", "system-dll", "physmap" or
 *         "reserved"
 */
const char *vm_arena_name(uint32_t va);

/**
 * @brief Map a run of pages onto a run of physical memory
 *
 * @return VmOk, or the first failure, after unmapping what this call mapped
 */
vm_error_t vm_map_range(VmSpace *space, uint32_t va, uint32_t pa, uint32_t size, uint32_t flags);

/**
 * @brief Unmap every present page in a run
 */
void vm_unmap_range(VmSpace *space, uint32_t va, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _VM_H_ */
