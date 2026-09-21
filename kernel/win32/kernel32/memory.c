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

#include "address_space.h"
#include "process.h"
#include "regions.h"
#include "thread.h"
#include "vm.h"

#define MEM_ALLOCATION_TYPES (MEM_RESERVE | MEM_COMMIT)

/* Every committed page is the program's, and read-write (ADR-032). */
#define COMMITTED_PAGE_FLAGS (VmPageWritable | VmPageUser)

/*
 * Windows 95 reserves with PAGE_NOACCESS and commits read-write inside it, and
 * the W95T memory programs do exactly that. A reservation's protection is never
 * observable, since every commit names its own, so accepting it there costs
 * nothing. A committed page is always read-write for now (ADR-032).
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

/*
 * An image is a region like any other to the map, but it is the loader's: the
 * program can neither commit into one nor free one (ADR-032, ADR-054).
 */
static bool is_reservation(const RegionMap *map, uint32_t address)
{
    const Region *region = regions_lookup(map, address);

    return region != NULL && region->kind == RegionReservation;
}

static regions_error_t commit_span(AddressSpace *space, uint32_t address, uint32_t size,
                                   DWORD protection)
{
    if (!is_reservation(&space->regions, address)) {
        return RegionsInvalidAddress;
    }

    return address_space_commit(space, address, size, protection, COMMITTED_PAGE_FLAGS);
}

void *WINAPI k32_VirtualAlloc(void *lpAddress, SIZE_T dwSize, DWORD flAllocationType,
                              DWORD flProtect)
{
    if (dwSize == 0 || !is_supported_protection(flAllocationType, flProtect) ||
        flAllocationType == 0 || (flAllocationType & ~MEM_ALLOCATION_TYPES) != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return NULL;
    }

    AddressSpace *space = process_address_space();
    uint32_t address = (uint32_t) (uintptr_t) lpAddress;
    bool commit = (flAllocationType & MEM_COMMIT) != 0;

    /*
     * Committing with no address has nothing to commit into, and Win32 reads it
     * as reserving and committing in one step. Refusing it would break programs
     * that were written against exactly that behaviour.
     */
    bool reserve = (flAllocationType & MEM_RESERVE) != 0 || address == 0;

    if (!reserve) {
        regions_error_t error = commit_span(space, address, dwSize, flProtect);
        if (error != RegionsOk) {
            thread_set_last_error(error_code(error));
            return NULL;
        }

        return (void *) (uintptr_t) (address & ~(REGIONS_PAGE_SIZE - 1));
    }

    uint32_t base;
    regions_error_t error =
        address_space_reserve(space, address, dwSize, RegionReservation, flProtect, &base);
    if (error != RegionsOk) {
        thread_set_last_error(error_code(error));
        return NULL;
    }

    if (commit) {
        uint32_t from = address == 0 ? base : address;

        error = commit_span(space, from, dwSize, flProtect);
        if (error != RegionsOk) {
            /* Half an allocation is not one the caller can ever free. */
            address_space_release(space, base);
            thread_set_last_error(error_code(error));
            return NULL;
        }
    }

    return (void *) (uintptr_t) base;
}

BOOL WINAPI k32_VirtualFree(void *lpAddress, SIZE_T dwSize, DWORD dwFreeType)
{
    AddressSpace *space = process_address_space();
    uint32_t address = (uint32_t) (uintptr_t) lpAddress;
    regions_error_t error;

    if (dwFreeType == MEM_RELEASE) {
        /* A release is always of the whole reservation, so a size is a mistake. */
        if (dwSize != 0) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        error = is_reservation(&space->regions, address) ? address_space_release(space, address)
                                                         : RegionsInvalidAddress;
    } else if (dwFreeType == MEM_DECOMMIT) {
        if (dwSize == 0) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return FALSE;
        }

        error = is_reservation(&space->regions, address)
                    ? address_space_decommit(space, address, dwSize)
                    : RegionsInvalidAddress;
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
