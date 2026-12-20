/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "address_space.h"

#include "frames.h"
#include "libk.h"
#include "physmap.h"

typedef struct
{
    AddressSpace *space;
    uint32_t page_flags;
} CommitContext;

static void unmap_and_free(AddressSpace *space, uint32_t page)
{
    uint32_t frame;

    if (vm_unmap_page(&space->vm, page, &frame) == VmOk) {
        frame_free(space->allocator, frame);
    }
}

/*
 * frame_alloc zeroes every frame, so a page is zero the first time the program
 * sees it without anything here having to write to it.
 */
static bool commit_pages(PhysRange range, uint32_t protection, void *context)
{
    CommitContext *commit = context;
    AddressSpace *space = commit->space;

    (void) protection;

    for (uint64_t page = range.base; page < range_end(range); page += VM_PAGE_SIZE) {
        uint32_t frame;

        if (frame_alloc(space->allocator, &frame) != PhysOk) {
            return false;
        }

        if (vm_map_page(&space->vm, (uint32_t) page, frame, commit->page_flags) != VmOk) {
            frame_free(space->allocator, frame);
            return false;
        }
    }

    return true;
}

static void decommit_pages(PhysRange range, void *context)
{
    AddressSpace *space = context;

    for (uint64_t page = range.base; page < range_end(range); page += VM_PAGE_SIZE) {
        unmap_and_free(space, (uint32_t) page);
    }
}

/* A shared region's pages: their frames belong to whoever shared them. */
static void unshare_pages(PhysRange range, void *context)
{
    AddressSpace *space = context;

    vm_unmap_range(&space->vm, range.base, range.size);
}

typedef struct
{
    AddressSpace *space;
    uint32_t address;
    uint32_t frames;
    uint32_t page_flags;
} ShareContext;

static bool share_pages(PhysRange range, uint32_t protection, void *context)
{
    ShareContext *share = context;

    (void) protection;

    return vm_map_range(&share->space->vm, range.base,
                        share->frames + (range.base - share->address), range.size,
                        share->page_flags) == VmOk;
}

/* The kind decides whether a region's frames go back with it. */
static regions_decommit_fn decommit_for(const AddressSpace *space, uint32_t base)
{
    for (size_t i = 0; i < space->regions.regions_capacity; i++) {
        const Region *region = &space->regions.regions[i];

        if (region->used && region->range.base == base) {
            return region->kind == RegionShared ? unshare_pages : decommit_pages;
        }
    }

    return decommit_pages;
}

/*
 * A commit refused part way has mapped the gaps before the one that failed,
 * but committed none of them. Those are exactly the pages of the span the
 * region map still calls uncommitted, since nothing else maps inside a region.
 */
static void undo_refused_commit(AddressSpace *space, uint32_t address, uint32_t size)
{
    uint64_t page = address & ~(VM_PAGE_SIZE - 1);
    uint64_t end = (uint64_t) address + size;

    for (; page < end; page += VM_PAGE_SIZE) {
        PhysRange range = {(uint32_t) page, VM_PAGE_SIZE};

        if (!regions_is_committed(&space->regions, range)) {
            unmap_and_free(space, (uint32_t) page);
        }
    }
}

/*
 * Room for the region map's tables (regions_room_fn): whole frames of the
 * space's allocator, the old table copied in and its frames given back. A
 * table's size is its entries' whole frames, so a table's bytes rounded up to
 * a frame are the frames it was given.
 */
static void *table_room(void *old, size_t old_bytes, size_t bytes, size_t *size_out, void *context)
{
    AddressSpace *space = context;
    PhysRange taken = {0, 0};
    void *table = NULL;

    if (bytes != 0) {
        uint64_t size = ((uint64_t) bytes + VM_PAGE_SIZE - 1U) & ~(uint64_t) (VM_PAGE_SIZE - 1U);

        if (size > 0xFFFFFFFFULL || phys_allocate_aligned_range(space->allocator, (uint32_t) size,
                                                                VM_PAGE_SIZE, &taken) != PhysOk) {
            return NULL;
        }
        table = phys_to_virt(taken.base);
        memset(table, 0, taken.size);
        if (old != NULL) {
            memcpy(table, old, old_bytes);
        }
        *size_out = taken.size;
    }
    if (old != NULL) {
        PhysRange given = {virt_to_phys_kernel_direct(old),
                           (uint32_t) ((old_bytes + VM_PAGE_SIZE - 1U) & ~(VM_PAGE_SIZE - 1U))};

        (void) phys_release_range(space->allocator, given);
    }

    return table;
}

bool address_space_create(AddressSpace *space, PhysAllocator *allocator, const VmSpace *kernel)
{
    space->allocator = allocator;
    space->changes = 0;
    regions_init(&space->regions, VM_USER_BASE, VM_SHARED_BASE, table_room, space);

    return vm_space_create(&space->vm, allocator, kernel) == VmOk;
}

size_t address_space_destroy(AddressSpace *space)
{
    for (size_t i = 0; i < space->regions.regions_capacity; i++) {
        const Region *region = &space->regions.regions[i];

        if (region->used) {
            regions_release(&space->regions, region->range.base,
                            region->kind == RegionShared ? unshare_pages : decommit_pages, space);
        }
    }
    regions_finish(&space->regions);

    return vm_space_destroy(&space->vm);
}

regions_error_t address_space_reserve(AddressSpace *space, uint32_t address, uint32_t size,
                                      region_kind_t kind, uint32_t protection, uint32_t *base_out)
{
    return regions_reserve(&space->regions, address, size, kind, protection, base_out);
}

/*
 * Only the pages that differ are touched, since every change reloads CR3. A
 * page touched loses its marks, which the space counts as a change.
 */
static void protect_pages(AddressSpace *space, uint32_t address, uint32_t size, uint32_t page_flags)
{
    uint64_t end = (uint64_t) address + size;
    bool changed = false;

    for (uint64_t page = address & ~(VM_PAGE_SIZE - 1); page < end; page += VM_PAGE_SIZE) {
        uint32_t flags = 0;

        vm_lookup(&space->vm, (uint32_t) page, NULL, &flags);
        if ((flags & ~(uint32_t) VmPagePresent) != (page_flags & ~(uint32_t) VmPagePresent)) {
            vm_protect_page(&space->vm, (uint32_t) page, page_flags);
            changed = true;
        }
    }
    if (changed) {
        space->changes++;
    }
}

regions_error_t address_space_commit(AddressSpace *space, uint32_t address, uint32_t size,
                                     uint32_t protection, uint32_t page_flags)
{
    CommitContext context = {space, page_flags};

    regions_error_t error =
        regions_commit(&space->regions, address, size, protection, commit_pages, &context);

    if (error == RegionsNoMemory) {
        undo_refused_commit(space, address, size);
    }
    if (error != RegionsOk) {
        return error;
    }

    /* Pages that were committed already take the new protection too. */
    protect_pages(space, address, size, page_flags);

    return RegionsOk;
}

regions_error_t address_space_protect(AddressSpace *space, uint32_t address, uint32_t size,
                                      uint32_t protection, uint32_t page_flags, uint32_t *old_out)
{
    regions_error_t error = regions_protect(&space->regions, address, size, protection, old_out);

    if (error == RegionsOk) {
        protect_pages(space, address, size, page_flags);
    }

    return error;
}

regions_error_t address_space_decommit(AddressSpace *space, uint32_t address, uint32_t size)
{
    space->changes++;

    return regions_decommit(&space->regions, address, size, decommit_pages, space);
}

regions_error_t address_space_release(AddressSpace *space, uint32_t base)
{
    space->changes++;

    return regions_release(&space->regions, base, decommit_for(space, base), space);
}

regions_error_t address_space_share(AddressSpace *space, uint32_t address, uint32_t size,
                                    uint32_t frames, uint32_t protection, uint32_t page_flags)
{
    uint32_t base;
    regions_error_t error =
        regions_reserve(&space->regions, address, size, RegionShared, protection, &base);

    if (error != RegionsOk) {
        return error;
    }
    if (base != address) {
        regions_release(&space->regions, base, unshare_pages, space);
        return RegionsInvalidAddress;
    }

    ShareContext context = {space, address, frames, page_flags};

    error = regions_commit(&space->regions, address, size, protection, share_pages, &context);
    if (error != RegionsOk) {
        /* Whatever was mapped before the refusal goes with the region. */
        vm_unmap_range(&space->vm, address, size);
        regions_release(&space->regions, base, unshare_pages, space);
    }

    return error;
}

regions_error_t address_space_share_anywhere(AddressSpace *space, uint32_t size, uint32_t frames,
                                             uint32_t protection, uint32_t page_flags,
                                             uint32_t *base_out)
{
    uint32_t base;
    regions_error_t error =
        regions_reserve(&space->regions, 0, size, RegionShared, protection, &base);

    if (error != RegionsOk) {
        return error;
    }
    /* The place found, then given back and shared: nothing else holds this space between. */
    (void) regions_release(&space->regions, base, unshare_pages, space);
    error = address_space_share(space, base, size, frames, protection, page_flags);
    if (error == RegionsOk) {
        *base_out = base;
    }

    return error;
}
