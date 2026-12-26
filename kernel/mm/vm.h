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
 * The part of the shared arena that file mappings are placed in. Its tables
 * are made at boot and shared by every process directory, so a view is at
 * the same address in every process, as on Windows 95. It starts above the
 * arena's first 4 MiB, which has no table at all: 0x80000000 itself stays
 * one no program may touch (Q42SYS bad shared). A program that maps its data
 * files whole may hold tens of megabytes at once. A mapping's pages are all in
 * memory, so only as much of the window as there is RAM gets tables
 * (paging_shared_views_size): 4 KiB for every 4 MiB, used or not.
 */
#define VM_SHARED_VIEWS_BASE 0x80400000U
#define VM_SHARED_VIEWS_SIZE 0x08000000U

/* What one page table covers. */
#define VM_TABLE_SPAN 0x00400000U

/*
 * The per-thread kernel stacks, at the start of the reserved kernel arena above
 * the direct map (protected-runtime spec §5.5). Sixty-four slots of a guard
 * page and a 32 KiB stack each, all inside one page table.
 */
#define VM_KERNEL_STACKS_BASE 0xE0000000U
#define VM_KERNEL_STACKS_SIZE 0x00240000U

/*
 * The x86 page table entry bits. Present is implied by every mapping that is
 * not VmPageNoAccess and is listed for lookups; nothing sets Accessed or Dirty
 * on purpose.
 *
 * VmPageNoAccess is one of the bits the processor leaves to software. The
 * entry keeps its frame but is not present, so any access faults and a later
 * change of protection finds the same contents: a committed PAGE_NOACCESS
 * page is still committed (protected-runtime spec §6.5, ADR-055).
 *
 * VmPageWriteCombined is the write-through bit, which picks the second entry
 * of the page attribute table, where card_memory_init put write combining. Its
 * card_memory_page_flags gives the bit only where the CPU has that table
 * (ADR-785).
 */
typedef enum
{
    VmPagePresent = 0x001,
    VmPageWritable = 0x002,
    VmPageUser = 0x004,
    VmPageWriteCombined = 0x008,
    VmPageNoAccess = 0x200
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
     * until paging is enabled; after that a reload of CR3 is the only flush,
     * and doing it for a space that is not the loaded one is harmless.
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
 * @brief Create an address space that shares the kernel's
 *
 * Every directory entry outside the user arena is copied from kernel, so the
 * kernel runs unchanged whichever of the two is loaded. So is the one covering
 * the system-DLL arena, which holds the pages every program shares, such as
 * KERNEL32's thunks (ADR-057). Those tables are built once at boot and never
 * freed, and nothing is ever mapped or unmapped in them through a space
 * created here, so the tables stay the kernel's (ADR-054).
 *
 * @param[out] space Receives the space
 * @param allocator Where its directory and tables are taken from
 * @param kernel The space whose kernel entries are shared
 * @return VmOk, or VmNoMemory
 */
vm_error_t vm_space_create(VmSpace *space, PhysAllocator *allocator, const VmSpace *kernel);

/**
 * @brief Give back a space made by vm_space_create: its user tables and directory
 *
 * The frames its pages map are not freed: they belong to whoever mapped them,
 * and a clean teardown has unmapped every one already. The space must not be
 * loaded in CR3.
 *
 * @return How many user pages were still mapped, which is zero after a clean
 *         teardown
 */
size_t vm_space_destroy(VmSpace *space);

/**
 * @brief Map one page
 *
 * @param space The address space
 * @param va Page-aligned virtual address
 * @param pa Page-aligned physical address
 * @param flags VmPageWritable, VmPageUser and VmPageNoAccess as wanted;
 *        present is implied unless VmPageNoAccess is given
 * @return VmOk, or why the page could not be mapped; nothing changes on failure
 */
vm_error_t vm_map_page(VmSpace *space, uint32_t va, uint32_t pa, uint32_t flags);

/**
 * @brief Make sure the table covering an address exists, mapping nothing in it
 *
 * A table outside the user arena is shared by value into every space created
 * afterwards, so one that must be seen by all of them has to exist before the
 * first is created.
 *
 * @return VmOk, or VmNoMemory
 */
vm_error_t vm_add_table(VmSpace *space, uint32_t va);

/**
 * @brief Remove one page's mapping, freeing its table once the table is empty
 *
 * Only a table inside the user arena is ever freed, and never the system-DLL
 * arena's. Those may be shared into every process directory, which would be
 * left pointing at a freed frame.
 *
 * @param space The address space
 * @param va Page-aligned virtual address
 * @param[out] old_pa Receives the physical page that was mapped; may be NULL
 * @return VmOk, or VmNotMapped
 */
vm_error_t vm_unmap_page(VmSpace *space, uint32_t va, uint32_t *old_pa);

/**
 * @brief Change a mapped page's access, keeping its frame
 *
 * VmPageNoAccess makes the page not present, and anything else makes it
 * present again, over the same frame.
 */
vm_error_t vm_protect_page(VmSpace *space, uint32_t va, uint32_t flags);

/**
 * @brief Where a page is mapped, and how
 *
 * @param space The address space
 * @param va Any virtual address; the page containing it is looked up
 * @param[out] pa Receives the physical address of that byte; may be NULL
 * @param[out] flags Receives the entry's vm_page_flag_t bits; may be NULL
 * @return Whether the page maps a frame: present, or kept by VmPageNoAccess
 */
bool vm_lookup(const VmSpace *space, uint32_t va, uint32_t *pa, uint32_t *flags);

/*
 * The processor's own marks on a page: set when the page is read or written
 * through its entry. vm_lookup never reports them, and every change of an
 * entry's flags drops them; only a page whose flags never change after it is
 * made, a file mapping's, can be asked what was done with it.
 */
typedef enum
{
    VmMarkAccessed = 0x020,
    VmMarkDirty = 0x040
} vm_mark_t;

/**
 * @brief A mapped page's vm_mark_t bits, zero when nothing is mapped there
 */
uint32_t vm_marks(const VmSpace *space, uint32_t va);

/**
 * @brief Mark a mapped page as the processor would have, had it made an access itself
 *
 * Setting a mark needs no TLB flush: an entry the processor holds without the
 * mark only gets it set again.
 *
 * @param written Whether the access wrote: dirty as well as accessed
 */
void vm_mark_used(const VmSpace *space, uint32_t va, bool written);

/**
 * @brief Clear a mapped page's dirty mark, so that its next write sets it again
 *
 * The TLB is flushed, or the processor would go on writing through an entry
 * it holds already dirty.
 */
void vm_clear_dirty(VmSpace *space, uint32_t va);

/**
 * @brief Which pages of a range a write marked dirty
 *
 * Bit i of @p map (byte i / 8, bit i % 8) is the range's i-th page counted
 * from the one holding @p va; pages past @p map_pages are not looked at.
 *
 * @return How many of the pages looked at are dirty
 */
uint32_t vm_dirty_pages(const VmSpace *space, uint32_t va, uint32_t size, uint8_t *map,
                        uint32_t map_pages);

/**
 * @brief Clear the dirty mark of every page of a range, with one TLB flush
 *
 * A DIB section's bytes are asked once a call whether its owner wrote them
 * since they were last read in; one flush for the whole range keeps that
 * cheap (ADR-253). No flush when no page was dirty.
 */
void vm_clear_dirty_range(VmSpace *space, uint32_t va, uint32_t size);

/**
 * @brief The flags of the directory entry covering an address
 *
 * @return The entry's vm_page_flag_t bits, zero when it has no table
 */
uint32_t vm_directory_flags(const VmSpace *space, uint32_t va);

/**
 * @brief Name the arena an address belongs to, for a fault report
 *
 * @return "null", "low", "private", "shared", "system-dll", "physmap",
 *         "kstack" or "reserved"
 */
const char *vm_arena_name(uint32_t va);

/**
 * @brief Map a run of pages onto a run of physical memory
 *
 * @return VmOk, or the first failure, after unmapping what this call mapped
 */
vm_error_t vm_map_range(VmSpace *space, uint32_t va, uint32_t pa, uint32_t size, uint32_t flags);

/**
 * @brief Unmap every page in a run that maps a frame
 */
void vm_unmap_range(VmSpace *space, uint32_t va, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _VM_H_ */
