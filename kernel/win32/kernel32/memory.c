/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The region map decides what is possible; these only check arguments and turn
 * its answers into last errors. The contract leaves several of those codes open,
 * and ADR-032 is where each one was settled.
 */

#include "kernel32.h"

#include "libk.h"
#include "paging.h"
#include "physmap.h"
#include "process.h"
#include "regions.h"
#include "thread.h"

#define MEM_ALLOCATION_TYPES (MEM_RESERVE | MEM_COMMIT)

static bool commit_pages(PhysRange range, void *context)
{
    (void) context;

    if (!paging_map_win32(range)) {
        return false;
    }

    memset(phys_to_virt(range.base), 0, range.size);

    return true;
}

static void decommit_pages(PhysRange range, void *context)
{
    (void) context;

    paging_unmap_win32(range);
}

/*
 * A commit refused part way has mapped the gaps before the one that failed,
 * but committed none of them. Those are exactly the pages of the span the
 * region map still calls uncommitted, since nothing else maps inside a
 * reservation.
 */
static void unmap_refused_commit(const RegionMap *map, uint32_t address, uint32_t size)
{
    uint32_t page = address & ~(REGIONS_PAGE_SIZE - 1);
    uint64_t end = (uint64_t) address + size;

    for (; page < end; page += REGIONS_PAGE_SIZE) {
        PhysRange range = {page, REGIONS_PAGE_SIZE};

        if (!regions_is_committed(map, range)) {
            paging_unmap_win32(range);
        }
    }
}

static regions_error_t commit_span(RegionMap *map, uint32_t address, uint32_t size)
{
    regions_error_t error = regions_commit(map, address, size, commit_pages, NULL);

    if (error == RegionsNoMemory) {
        unmap_refused_commit(map, address, size);
    }

    return error;
}

/*
 * Windows 95 reserves with PAGE_NOACCESS and commits read-write inside it, and
 * the W95T memory programs do exactly that. A reservation's protection is never
 * observable, since every commit names its own, so accepting it there costs
 * nothing. A committed page is always read-write until page tables exist
 * (ADR-032).
 */
static bool is_supported_protection(DWORD flAllocationType, DWORD flProtect)
{
    return flProtect == PAGE_READWRITE ||
           (flProtect == PAGE_NOACCESS && flAllocationType == MEM_RESERVE);
}

static DWORD error_code(regions_error_t error)
{
    return error == RegionsNoMemory ? ERROR_NOT_ENOUGH_MEMORY : ERROR_INVALID_ADDRESS;
}

void *WINAPI k32_VirtualAlloc(void *lpAddress, SIZE_T dwSize, DWORD flAllocationType,
                              DWORD flProtect)
{
    if (dwSize == 0 || !is_supported_protection(flAllocationType, flProtect) ||
        flAllocationType == 0 || (flAllocationType & ~MEM_ALLOCATION_TYPES) != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    RegionMap *map = process_memory();
    uint32_t address = (uint32_t) (uintptr_t) lpAddress;
    bool commit = (flAllocationType & MEM_COMMIT) != 0;

    /*
     * Committing with no address has nothing to commit into, and Win32 reads it
     * as reserving and committing in one step. Refusing it would break programs
     * that were written against exactly that behaviour.
     */
    bool reserve = (flAllocationType & MEM_RESERVE) != 0 || address == 0;

    if (!reserve) {
        regions_error_t error = commit_span(map, address, dwSize);
        if (error != RegionsOk) {
            thread_set_last_error(error_code(error));
            return NULL;
        }

        return (void *) (uintptr_t) (address & ~(REGIONS_PAGE_SIZE - 1));
    }

    uint32_t base;
    regions_error_t error = regions_reserve(map, address, dwSize, &base);
    if (error != RegionsOk) {
        thread_set_last_error(error_code(error));
        return NULL;
    }

    if (commit) {
        uint32_t from = address == 0 ? base : address;

        error = commit_span(map, from, dwSize);
        if (error != RegionsOk) {
            /* Half an allocation is not one the caller can ever free. */
            regions_release(map, base, decommit_pages, NULL);
            thread_set_last_error(error_code(error));
            return NULL;
        }
    }

    return (void *) (uintptr_t) base;
}

BOOL WINAPI k32_VirtualFree(void *lpAddress, SIZE_T dwSize, DWORD dwFreeType)
{
    RegionMap *map = process_memory();
    uint32_t address = (uint32_t) (uintptr_t) lpAddress;
    regions_error_t error;

    if (dwFreeType == MEM_RELEASE) {
        /* A release is always of the whole reservation, so a size is a mistake. */
        if (dwSize != 0) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        error = regions_release(map, address, decommit_pages, NULL);
    } else if (dwFreeType == MEM_DECOMMIT) {
        if (dwSize == 0) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        error = regions_decommit(map, address, dwSize, decommit_pages, NULL);
    } else {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    if (error != RegionsOk) {
        thread_set_last_error(error_code(error));
        return FALSE;
    }

    return TRUE;
}
