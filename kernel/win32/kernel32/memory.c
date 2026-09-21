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
#include "process.h"
#include "regions.h"
#include "thread.h"

#define MEM_ALLOCATION_TYPES (MEM_RESERVE | MEM_COMMIT)

static void zero_committed(PhysRange range, void *context)
{
    (void) context;

    /* Identity mapped, so the range is the memory the program will see. */
    memset((void *) (uintptr_t) range.base, 0, range.size);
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
        regions_error_t error = regions_commit(map, address, dwSize, zero_committed, NULL);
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

        error = regions_commit(map, from, dwSize, zero_committed, NULL);
        if (error != RegionsOk) {
            /* Half an allocation is not one the caller can ever free. */
            regions_release(map, base);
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

        error = regions_release(map, address);
    } else if (dwFreeType == MEM_DECOMMIT) {
        if (dwSize == 0) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        error = regions_decommit(map, address, dwSize);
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
