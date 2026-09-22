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
 * and ADR-032 and ADR-055 are where each one was settled.
 */

#include "kernel32.h"

#include "address_space.h"
#include "frames.h"
#include "process.h"
#include "regions.h"
#include "thread.h"
#include "vm.h"

#define MEM_ALLOCATION_TYPES (MEM_RESERVE | MEM_COMMIT)

/*
 * The page table bits that enforce a protection, or false for one that is
 * refused. Every committed page is the program's own (ADR-055).
 */
static bool page_flags_for(DWORD protection, uint32_t *flags_out)
{
    switch (protection) {
    case PAGE_NOACCESS:
        *flags_out = VmPageNoAccess | VmPageUser;
        return true;
    case PAGE_READONLY:
    case PAGE_EXECUTE:
    case PAGE_EXECUTE_READ:
        *flags_out = VmPageUser;
        return true;
    case PAGE_READWRITE:
    case PAGE_EXECUTE_READWRITE:
        *flags_out = VmPageWritable | VmPageUser;
        return true;
    default:
        return false;
    }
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
                                   DWORD protection, uint32_t flags)
{
    if (!is_reservation(&space->regions, address)) {
        return RegionsInvalidAddress;
    }

    return address_space_commit(space, address, size, protection, flags);
}

void *WINAPI k32_VirtualAlloc(void *lpAddress, SIZE_T dwSize, DWORD flAllocationType,
                              DWORD flProtect)
{
    uint32_t flags;

    if (dwSize == 0 || !page_flags_for(flProtect, &flags) || flAllocationType == 0 ||
        (flAllocationType & ~MEM_ALLOCATION_TYPES) != 0) {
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
        regions_error_t error = commit_span(space, address, dwSize, flProtect, flags);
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

        error = commit_span(space, from, dwSize, flProtect, flags);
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

BOOL WINAPI k32_VirtualProtect(void *lpAddress, SIZE_T dwSize, DWORD flNewProtect,
                               DWORD *lpflOldProtect)
{
    uint32_t flags;
    uint32_t old = 0;

    /* Windows NT refuses a missing old-protection pointer too (ADR-055). */
    if (dwSize == 0 || lpflOldProtect == NULL || !page_flags_for(flNewProtect, &flags)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return FALSE;
    }

    /* Checked first, so a protection is never changed without being reported. */
    if (!process_user_writable(lpflOldProtect, sizeof(*lpflOldProtect))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    regions_error_t error =
        address_space_protect(process_address_space(), (uint32_t) (uintptr_t) lpAddress, dwSize,
                              flNewProtect, flags, &old);
    if (error != RegionsOk) {
        thread_set_last_error(error_code(error));
        return FALSE;
    }

    *lpflOldProtect = old;

    return TRUE;
}

/*
 * The region map answers, never the page tables: a committed PAGE_NOACCESS
 * page is not present in hardware and is still committed (protected-runtime
 * specification section 6.8, ADR-055).
 */
SIZE_T WINAPI k32_VirtualQuery(const void *lpAddress, MEMORY_BASIC_INFORMATION *lpBuffer,
                               SIZE_T dwLength)
{
    RegionsQuery query;

    if (dwLength < sizeof(MEMORY_BASIC_INFORMATION)) {
        thread_set_last_error(ERROR_BAD_LENGTH);
        return 0;
    }

    if (lpBuffer == NULL ||
        !regions_query(process_memory(), (uint32_t) (uintptr_t) lpAddress, &query)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (!process_user_writable(lpBuffer, sizeof(*lpBuffer))) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    const Region *region = query.region;

    lpBuffer->BaseAddress = (void *) (uintptr_t) query.run.base;
    lpBuffer->AllocationBase = region != NULL ? (void *) (uintptr_t) region->range.base : NULL;
    lpBuffer->AllocationProtect = region != NULL ? region->protection : 0;
    lpBuffer->RegionSize = query.run.size;
    lpBuffer->Protect = query.protection;

    switch (query.state) {
    case RegionPageCommitted:
        lpBuffer->State = MEM_COMMIT;
        break;
    case RegionPageReserved:
        lpBuffer->State = MEM_RESERVE;
        break;
    case RegionPageFree:
    default:
        lpBuffer->State = MEM_FREE;
        break;
    }

    if (region == NULL) {
        lpBuffer->Type = 0;
    } else {
        lpBuffer->Type = region->kind == RegionImage ? MEM_IMAGE : MEM_PRIVATE;
    }

    return sizeof(MEMORY_BASIC_INFORMATION);
}

/*
 * Fixed values but for the processor, which is the strict profile's 80386 and
 * the one there is. Windows 95 leaves the level and revision at zero
 * (ADR-055).
 */
void WINAPI k32_GetSystemInfo(SYSTEM_INFO *lpSystemInfo)
{
    /* A block it cannot fill is an application fault, as for GetStartupInfoA
     * (ADR-031, ADR-057). */
    if (!process_user_writable(lpSystemInfo, sizeof(*lpSystemInfo))) {
        process_abort("GetSystemInfo");
    }

    lpSystemInfo->wProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
    lpSystemInfo->wReserved = 0;
    lpSystemInfo->dwPageSize = VM_PAGE_SIZE;
    lpSystemInfo->lpMinimumApplicationAddress = (void *) (uintptr_t) VM_USER_BASE;
    lpSystemInfo->lpMaximumApplicationAddress = (void *) (uintptr_t) (VM_SHARED_BASE - 1);
    lpSystemInfo->dwActiveProcessorMask = 1;
    lpSystemInfo->dwNumberOfProcessors = 1;
    lpSystemInfo->dwProcessorType = PROCESSOR_INTEL_386;
    lpSystemInfo->dwAllocationGranularity = REGIONS_GRANULARITY;
    lpSystemInfo->wProcessorLevel = 0;
    lpSystemInfo->wProcessorRevision = 0;
}

static SIZE_T reserved_bytes(const RegionMap *map)
{
    SIZE_T total = 0;

    for (size_t i = 0; i < REGIONS_CAPACITY; i++) {
        if (map->regions[i].used) {
            total += map->regions[i].range.size;
        }
    }

    return total;
}

/*
 * Physical memory is what the kernel manages, capped, and what frames it has
 * left. There is no swap, so the page file repeats the physical figures rather
 * than being zero, which a program may well divide by (ADR-055).
 */
void WINAPI k32_GlobalMemoryStatus(MEMORYSTATUS *lpBuffer)
{
    if (!process_user_writable(lpBuffer, sizeof(*lpBuffer))) {
        process_abort("GlobalMemoryStatus");
    }

    AddressSpace *space = process_address_space();
    SIZE_T total = (SIZE_T) phys_usable_bytes(space->allocator);
    SIZE_T available = (SIZE_T) frame_free_count(space->allocator) * VM_PAGE_SIZE;
    SIZE_T arena = VM_SHARED_BASE - VM_USER_BASE;

    /* In KiB, so the percentage fits 32 bits without a 64-bit division. */
    uint32_t total_kib = total / 1024;
    uint32_t used_kib = total_kib - available / 1024;

    lpBuffer->dwLength = sizeof(MEMORYSTATUS);
    lpBuffer->dwMemoryLoad = total_kib != 0 ? used_kib * 100 / total_kib : 0;
    lpBuffer->dwTotalPhys = total;
    lpBuffer->dwAvailPhys = available;
    lpBuffer->dwTotalPageFile = total;
    lpBuffer->dwAvailPageFile = available;
    lpBuffer->dwTotalVirtual = arena;
    lpBuffer->dwAvailVirtual = arena - reserved_bytes(&space->regions);
}
