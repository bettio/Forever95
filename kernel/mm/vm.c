/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "vm.h"

#include "frames.h"
#include "physmap.h"

#define ENTRIES_PER_TABLE 1024U
#define ENTRY_FLAGS_MASK 0xFFFU
#define ENTRY_FRAME_MASK (~ENTRY_FLAGS_MASK)
#define PAGE_FLAGS_MASK                                                                            \
    (VmPagePresent | VmPageWritable | VmPageUser | VmPageWriteCombined | VmPageNoAccess)
#define HOLDS_FRAME (VmPagePresent | VmPageNoAccess)

static uint32_t directory_index(uint32_t va)
{
    return va >> 22;
}

static bool is_user_arena(uint32_t va)
{
    return va >= VM_USER_BASE && va < VM_USER_LIMIT;
}

/*
 * The tables of the user arena that belong to no process: the one covering
 * the system-DLL arena, and the file-mapping window's. Each is built in the
 * kernel's directory at boot and copied into every process directory like
 * the kernel's own (ADR-057), so what is mapped through it is mapped for
 * every process at once.
 */
static bool is_shared_table(uint32_t va)
{
    return directory_index(va) == directory_index(VM_SYSTEM_DLL_BASE) ||
           (va >= VM_SHARED_VIEWS_BASE && va - VM_SHARED_VIEWS_BASE < VM_SHARED_VIEWS_SIZE);
}

/* A table a process directory owns, and so frees, rather than shares. */
static bool is_private_table(uint32_t va)
{
    return is_user_arena(va) && !is_shared_table(va);
}

static uint32_t table_index(uint32_t va)
{
    return (va >> 12) & (ENTRIES_PER_TABLE - 1);
}

static uint32_t *entries(uint32_t frame)
{
    return phys_to_virt(frame & ENTRY_FRAME_MASK);
}

static bool is_page_aligned(uint32_t address)
{
    return (address & (VM_PAGE_SIZE - 1)) == 0;
}

/*
 * The hardware takes the stricter of the directory and table entry, so a
 * table inside the user arena is writable and user in its directory entry and
 * every page decides for itself. One outside it never carries the user bit,
 * which keeps every page there supervisor whatever its own entry says
 * (protected-runtime spec §23, invariant 3).
 */
static uint32_t directory_entry_flags(uint32_t va)
{
    uint32_t flags = VmPagePresent | VmPageWritable;

    return is_user_arena(va) ? flags | VmPageUser : flags;
}

/* A no-access page is not present, but its frame is still the entry's. */
static uint32_t entry_for(uint32_t pa, uint32_t flags)
{
    uint32_t bits = flags & PAGE_FLAGS_MASK & ~(uint32_t) VmPagePresent;

    return (flags & VmPageNoAccess) != 0 ? pa | bits : pa | bits | VmPagePresent;
}

static bool is_table_empty(const uint32_t *table)
{
    for (uint32_t i = 0; i < ENTRIES_PER_TABLE; i++) {
        if (table[i] != 0) {
            return false;
        }
    }

    return true;
}

/*
 * A mark set or cleared in one instruction, which no interrupt can split. The
 * processor sets an entry's accessed and dirty marks on its own, for whichever
 * thread touches the page; a thread switched away between loading the entry
 * and storing it back would store, over a mark set meanwhile, a word without
 * it, and a dirty page would never be written back (ADR-353). The host build
 * has no interrupts, and no such instructions to ask for.
 */
static void entry_set_marks(uint32_t *entry, uint32_t marks)
{
#if defined(__i386__)
    __asm__ __volatile__("orl %1, %0" : "+m"(*entry) : "ir"(marks) : "memory");
#else
    *entry |= marks;
#endif
}

static void entry_clear_marks(uint32_t *entry, uint32_t marks)
{
#if defined(__i386__)
    __asm__ __volatile__("andl %1, %0" : "+m"(*entry) : "ir"(~marks) : "memory");
#else
    *entry &= ~marks;
#endif
}

static void invalidate(const VmSpace *space)
{
    if (space->invalidate != NULL) {
        space->invalidate();
    }
}

static uint32_t *find_entry(const VmSpace *space, uint32_t va)
{
    uint32_t directory_entry = entries(space->directory)[directory_index(va)];

    if ((directory_entry & VmPagePresent) == 0) {
        return NULL;
    }

    return &entries(directory_entry)[table_index(va)];
}

/* Without invalidating, so a range pays for one flush rather than one per page. */
static vm_error_t unmap_page(VmSpace *space, uint32_t va, uint32_t *old_pa)
{
    uint32_t *entry = find_entry(space, va);

    if (entry == NULL || (*entry & HOLDS_FRAME) == 0) {
        return VmNotMapped;
    }

    if (old_pa != NULL) {
        *old_pa = *entry & ENTRY_FRAME_MASK;
    }
    *entry = 0;

    /* Out of the directory before its frame is given back, so no walk ever reaches a freed table.
     */
    uint32_t *directory_entry = &entries(space->directory)[directory_index(va)];
    if (is_private_table(va) && is_table_empty(entries(*directory_entry))) {
        uint32_t table = *directory_entry & ENTRY_FRAME_MASK;

        *directory_entry = 0;
        frame_free(space->allocator, table);
    }

    return VmOk;
}

vm_error_t vm_space_init(VmSpace *space, PhysAllocator *allocator)
{
    uint32_t directory;

    if (frame_alloc(allocator, &directory) != PhysOk) {
        return VmNoMemory;
    }

    space->allocator = allocator;
    space->directory = directory;
    space->invalidate = NULL;

    return VmOk;
}

vm_error_t vm_space_create(VmSpace *space, PhysAllocator *allocator, const VmSpace *kernel)
{
    vm_error_t error = vm_space_init(space, allocator);
    if (error != VmOk) {
        return error;
    }

    uint32_t *directory = entries(space->directory);
    const uint32_t *shared = entries(kernel->directory);

    for (uint32_t i = 0; i < ENTRIES_PER_TABLE; i++) {
        if (!is_private_table(i << 22)) {
            directory[i] = shared[i];
        }
    }

    space->invalidate = kernel->invalidate;

    return VmOk;
}

size_t vm_space_destroy(VmSpace *space)
{
    uint32_t *directory = entries(space->directory);
    size_t still_mapped = 0;

    for (uint32_t i = 0; i < ENTRIES_PER_TABLE; i++) {
        if (!is_private_table(i << 22) || (directory[i] & VmPagePresent) == 0) {
            continue;
        }

        const uint32_t *table = entries(directory[i]);

        for (uint32_t j = 0; j < ENTRIES_PER_TABLE; j++) {
            if ((table[j] & HOLDS_FRAME) != 0) {
                still_mapped++;
            }
        }

        frame_free(space->allocator, directory[i] & ENTRY_FRAME_MASK);
        directory[i] = 0;
    }

    frame_free(space->allocator, space->directory);
    space->directory = 0;

    return still_mapped;
}

vm_error_t vm_add_table(VmSpace *space, uint32_t va)
{
    uint32_t *directory_entry = &entries(space->directory)[directory_index(va)];

    if ((*directory_entry & VmPagePresent) != 0) {
        return VmOk;
    }

    uint32_t table;

    if (frame_alloc(space->allocator, &table) != PhysOk) {
        return VmNoMemory;
    }

    *directory_entry = table | directory_entry_flags(va);

    return VmOk;
}

vm_error_t vm_map_page(VmSpace *space, uint32_t va, uint32_t pa, uint32_t flags)
{
    if (!is_page_aligned(va) || !is_page_aligned(pa)) {
        return VmMisaligned;
    }

    if ((flags & VmPageUser) != 0 && !is_user_arena(va)) {
        return VmOutsideUserArena;
    }

    vm_error_t error = vm_add_table(space, va);
    if (error != VmOk) {
        return error;
    }

    uint32_t *entry = find_entry(space, va);

    if ((*entry & HOLDS_FRAME) != 0) {
        return VmAlreadyMapped;
    }

    /* A non-present entry is never cached, so adding one needs no flush. */
    *entry = entry_for(pa, flags);

    return VmOk;
}

vm_error_t vm_unmap_page(VmSpace *space, uint32_t va, uint32_t *old_pa)
{
    if (!is_page_aligned(va)) {
        return VmMisaligned;
    }

    vm_error_t error = unmap_page(space, va, old_pa);
    if (error == VmOk) {
        invalidate(space);
    }

    return error;
}

vm_error_t vm_protect_page(VmSpace *space, uint32_t va, uint32_t flags)
{
    if (!is_page_aligned(va)) {
        return VmMisaligned;
    }

    if ((flags & VmPageUser) != 0 && !is_user_arena(va)) {
        return VmOutsideUserArena;
    }

    uint32_t *entry = find_entry(space, va);

    if (entry == NULL || (*entry & HOLDS_FRAME) == 0) {
        return VmNotMapped;
    }

    *entry = entry_for(*entry & ENTRY_FRAME_MASK, flags);
    invalidate(space);

    return VmOk;
}

bool vm_lookup(const VmSpace *space, uint32_t va, uint32_t *pa, uint32_t *flags)
{
    const uint32_t *entry = find_entry(space, va);

    if (entry == NULL || (*entry & HOLDS_FRAME) == 0) {
        return false;
    }

    if (pa != NULL) {
        *pa = (*entry & ENTRY_FRAME_MASK) | (va & (VM_PAGE_SIZE - 1));
    }
    if (flags != NULL) {
        *flags = *entry & PAGE_FLAGS_MASK;
    }

    return true;
}

uint32_t vm_marks(const VmSpace *space, uint32_t va)
{
    const uint32_t *entry = find_entry(space, va);

    if (entry == NULL || (*entry & HOLDS_FRAME) == 0) {
        return 0;
    }

    return *entry & (VmMarkAccessed | VmMarkDirty);
}

void vm_mark_used(const VmSpace *space, uint32_t va, bool written)
{
    uint32_t *entry = find_entry(space, va);

    if (entry != NULL && (*entry & HOLDS_FRAME) != 0) {
        entry_set_marks(entry, written ? (uint32_t) (VmMarkAccessed | VmMarkDirty)
                                       : (uint32_t) VmMarkAccessed);
    }
}

void vm_clear_dirty(VmSpace *space, uint32_t va)
{
    uint32_t *entry = find_entry(space, va);

    if (entry != NULL && (*entry & VmMarkDirty) != 0) {
        entry_clear_marks(entry, VmMarkDirty);
        invalidate(space);
    }
}

/* How many pages [va, va + size) spans; 0 for an empty range. */
static uint32_t pages_spanned(uint32_t va, uint32_t size)
{
    uint32_t first = va & ~(VM_PAGE_SIZE - 1U);
    uint64_t end = (uint64_t) va + size;

    if (size == 0) {
        return 0;
    }

    return (uint32_t) ((end - first + VM_PAGE_SIZE - 1U) / VM_PAGE_SIZE);
}

uint32_t vm_dirty_pages(const VmSpace *space, uint32_t va, uint32_t size, uint8_t *map,
                        uint32_t map_pages)
{
    uint32_t pages = pages_spanned(va, size);
    uint32_t first = va & ~(VM_PAGE_SIZE - 1U);
    uint32_t dirty = 0;

    if (pages > map_pages) {
        pages = map_pages;
    }
    for (uint32_t byte = 0; byte < (map_pages + 7U) / 8U; byte++) {
        map[byte] = 0;
    }
    for (uint32_t index = 0; index < pages; index++) {
        if ((vm_marks(space, first + index * VM_PAGE_SIZE) & VmMarkDirty) != 0) {
            map[index / 8U] |= (uint8_t) (1U << (index % 8U));
            dirty++;
        }
    }

    return dirty;
}

void vm_clear_dirty_range(VmSpace *space, uint32_t va, uint32_t size)
{
    uint32_t pages = pages_spanned(va, size);
    uint32_t first = va & ~(VM_PAGE_SIZE - 1U);
    bool cleared = false;

    for (uint32_t index = 0; index < pages; index++) {
        uint32_t *entry = find_entry(space, first + index * VM_PAGE_SIZE);

        if (entry != NULL && (*entry & VmMarkDirty) != 0) {
            entry_clear_marks(entry, VmMarkDirty);
            cleared = true;
        }
    }
    if (cleared) {
        invalidate(space);
    }
}

uint32_t vm_directory_flags(const VmSpace *space, uint32_t va)
{
    return entries(space->directory)[directory_index(va)] & PAGE_FLAGS_MASK;
}

const char *vm_arena_name(uint32_t va)
{
    if (va < VM_PAGE_SIZE) {
        return "null";
    }
    if (va < VM_USER_BASE) {
        return "low";
    }
    if (va < VM_SHARED_BASE) {
        return "private";
    }
    if (va < VM_SYSTEM_DLL_BASE) {
        return "shared";
    }
    if (va < PHYSMAP_BASE) {
        return "system-dll";
    }
    if (va < PHYSMAP_LIMIT) {
        return "physmap";
    }
    if (va >= VM_KERNEL_STACKS_BASE && va - VM_KERNEL_STACKS_BASE < VM_KERNEL_STACKS_SIZE) {
        return "kstack";
    }

    return "reserved";
}

vm_error_t vm_map_range(VmSpace *space, uint32_t va, uint32_t pa, uint32_t size, uint32_t flags)
{
    for (uint32_t offset = 0; offset < size; offset += VM_PAGE_SIZE) {
        vm_error_t error = vm_map_page(space, va + offset, pa + offset, flags);

        if (error != VmOk) {
            for (uint32_t undo = 0; undo < offset; undo += VM_PAGE_SIZE) {
                unmap_page(space, va + undo, NULL);
            }
            invalidate(space);

            return error;
        }
    }

    return VmOk;
}

void vm_unmap_range(VmSpace *space, uint32_t va, uint32_t size)
{
    for (uint32_t offset = 0; offset < size; offset += VM_PAGE_SIZE) {
        unmap_page(space, va + offset, NULL);
    }

    invalidate(space);
}
