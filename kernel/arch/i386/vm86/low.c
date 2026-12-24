/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "low.h"

#include <stdint.h>

#include "abi.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "shared_objects.h"

#define ENTRIES_PER_TABLE 1024U
#define LOW_PAGES (VM86_LOW_SIZE / VM_PAGE_SIZE)
#define FRAME_MASK 0xFFFFF000U
#define USER_ENTRY (VmPagePresent | VmPageWritable | VmPageUser)

/*
 * What the processor writes in an entry it walks: the kernel's own reads and
 * writes through this copy, while the space is loaded, set them here and not
 * in the kernel's table, and they say nothing of the mapping.
 */
#define WALKED_BITS 0x60U

static uint32_t *directory_of(const VmSpace *space)
{
    return phys_to_virt(space->directory);
}

static const uint32_t *kernel_first_table(void)
{
    return phys_to_virt(directory_of(paging_kernel_space())[0] & FRAME_MASK);
}

static void flush(const VmSpace *space)
{
    if (space->invalidate != NULL) {
        space->invalidate();
    }
}

/*
 * The directory's first entry is the only one a space does not share by
 * value with the kernel's: real-mode code addresses linear 0 to 1 MiB, which
 * every other process keeps unmapped so that null pointers fault. Nothing in
 * the kernel touches that megabyte after boot, so the copy of the kernel's
 * other entries cannot go stale (option (a) of the master plan's §11).
 */
/* Whether a space holds the machine's own first megabyte (ADR-401). */
static bool physical_held;

/* A first table of the space's own, its low entries filled by first_page, the kernel's above. */
static bool give_table(VmSpace *space, Vm86Low *low, uint32_t first_page)
{
    PhysRange table;

    if (phys_allocate_aligned_range(space->allocator, VM_PAGE_SIZE, VM_PAGE_SIZE, &table) !=
        PhysOk) {
        return false;
    }

    uint32_t *entries = phys_to_virt(table.base);

    memcpy(entries, kernel_first_table(), VM_PAGE_SIZE);
    for (uint32_t page = 0; page < LOW_PAGES; page++) {
        entries[page] = (first_page + page * VM_PAGE_SIZE) | USER_ENTRY;
    }
    directory_of(space)[0] = table.base | USER_ENTRY;
    low->table = table;
    flush(space);

    return true;
}

vm86_physical_t vm86_low_give_physical(VmSpace *space, Vm86Low *low)
{
    if (low->table.size != 0) {
        return low->physical ? Vm86PhysicalGiven : Vm86PhysicalOwnCopy;
    }
    if (physical_held) {
        return Vm86PhysicalBusy;
    }
    if (!give_table(space, low, 0)) {
        return Vm86PhysicalNoMemory;
    }
    low->memory = (PhysRange) {.base = 0, .size = VM86_LOW_SIZE};
    low->physical = true;
    physical_held = true;

    return Vm86PhysicalGiven;
}

bool vm86_low_physical_held(void)
{
    return physical_held;
}

uint32_t vm86_low_give(VmSpace *space, Vm86Low *low)
{
    PhysRange table;
    PhysRange memory;

    if (low->table.size != 0) {
        return 0;
    }
    if (phys_allocate_aligned_range(space->allocator, VM_PAGE_SIZE, VM_PAGE_SIZE, &table) !=
        PhysOk) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }
    if (phys_allocate_aligned_range(space->allocator, VM86_LOW_SIZE, VM_PAGE_SIZE, &memory) !=
        PhysOk) {
        phys_release_range(space->allocator, table);
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    uint32_t *entries = phys_to_virt(table.base);

    memcpy(entries, kernel_first_table(), VM_PAGE_SIZE);
    memset(phys_to_virt(memory.base), 0, VM86_LOW_SIZE);
    for (uint32_t page = 0; page < LOW_PAGES; page++) {
        entries[page] = (memory.base + page * VM_PAGE_SIZE) | USER_ENTRY;
    }
    directory_of(space)[0] = table.base | USER_ENTRY;
    low->table = table;
    low->memory = memory;
    flush(space);

    return 0;
}

void vm86_low_show(VmSpace *space, Vm86Low *low, const uint32_t *frames, struct SharedObject *video)
{
    uint32_t *entries = phys_to_virt(low->table.base);
    uint32_t own = low->memory.base + VM86_VIDEO_START;

    for (uint32_t page = 0; page < VM86_VIDEO_PAGES; page++) {
        uint32_t frame = frames == NULL ? own + page * VM_PAGE_SIZE : frames[page];

        entries[VM86_VIDEO_START / VM_PAGE_SIZE + page] = frame == 0 ? 0 : frame | USER_ENTRY;
    }
    flush(space);
    if (low->video != NULL) {
        shared_objects_release(shared_objects_machine(), low->video);
    }
    low->video = video;
}

void vm86_low_release(VmSpace *space, Vm86Low *low)
{
    if (low->table.size == 0) {
        return;
    }

    const uint32_t *entries = phys_to_virt(low->table.base);
    const uint32_t *kernel = kernel_first_table();

    for (uint32_t page = LOW_PAGES; page < ENTRIES_PER_TABLE; page++) {
        if (((entries[page] ^ kernel[page]) & ~WALKED_BITS) != 0) {
            panic("a VM's first page table lost the kernel's entries");
        }
    }
    directory_of(space)[0] = directory_of(paging_kernel_space())[0];
    flush(space);
    phys_release_range(space->allocator, low->table);
    if (low->physical) {
        physical_held = false;
    } else {
        phys_release_range(space->allocator, low->memory);
    }
    if (low->video != NULL) {
        shared_objects_release(shared_objects_machine(), low->video);
    }
    memset(low, 0, sizeof(*low));
}
