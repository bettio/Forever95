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
#include "irq.h"
#include "libk.h"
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

    /*
     * Every page committed is zeroed, and a large commit takes longer than a
     * tick. The program's own space is all it touches (ADR-079).
     */
    irq_window_enter();
    regions_error_t result = address_space_commit(space, address, size, protection, flags);
    irq_window_leave();

    return result;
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

    if (!process_copy_out(lpflOldProtect, &old, sizeof(old))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * The processor sees what a program writes over its own code by the next jump,
 * and the way back from this call is one. Windows 95 asks nothing of the handle
 * or the range (Q119STB flush).
 */
BOOL WINAPI k32_FlushInstructionCache(DWORD hProcess, const void *lpBaseAddress, SIZE_T dwSize)
{
    (void) hProcess;
    (void) lpBaseAddress;
    (void) dwSize;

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

    if (lpBuffer == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    MEMORY_BASIC_INFORMATION info;

    if (!regions_query(process_memory(), (uint32_t) (uintptr_t) lpAddress, &query)) {
        /* A view's pages are the shared window's, which no region of the process holds. */
        if (!kernel32_mapping_query((uint32_t) (uintptr_t) lpAddress, &info)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return 0;
        }
        if (!process_copy_out(lpBuffer, &info, sizeof(info))) {
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }

        return sizeof(MEMORY_BASIC_INFORMATION);
    }

    const Region *region = query.region;

    /* Zeroed first, so no field this body leaves alone carries kernel stack out. */
    memset(&info, 0, sizeof(info));

    info.BaseAddress = (void *) (uintptr_t) query.run.base;
    info.AllocationBase = region != NULL ? (void *) (uintptr_t) region->range.base : NULL;
    info.AllocationProtect = region != NULL ? region->protection : 0;
    info.RegionSize = query.run.size;
    info.Protect = query.protection;

    switch (query.state) {
    case RegionPageCommitted:
        info.State = MEM_COMMIT;
        break;
    case RegionPageReserved:
        info.State = MEM_RESERVE;
        break;
    case RegionPageFree:
    default:
        info.State = MEM_FREE;
        break;
    }

    if (region == NULL) {
        info.Type = 0;
    } else {
        info.Type = region->kind == RegionImage ? MEM_IMAGE : MEM_PRIVATE;
    }

    if (!process_copy_out(lpBuffer, &info, sizeof(info))) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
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
    SYSTEM_INFO info;

    memset(&info, 0, sizeof(info));

    info.wProcessorArchitecture = PROCESSOR_ARCHITECTURE_INTEL;
    info.wReserved = 0;
    info.dwPageSize = VM_PAGE_SIZE;
    info.lpMinimumApplicationAddress = (void *) (uintptr_t) VM_USER_BASE;
    info.lpMaximumApplicationAddress = (void *) (uintptr_t) (VM_SHARED_BASE - 1);
    info.dwActiveProcessorMask = 1;
    info.dwNumberOfProcessors = 1;
    info.dwProcessorType = PROCESSOR_INTEL_386;
    info.dwAllocationGranularity = REGIONS_GRANULARITY;
    info.wProcessorLevel = 0;
    info.wProcessorRevision = 0;

    /* A block it cannot fill is an application fault, as for GetStartupInfoA
     * (ADR-031, ADR-057). */
    if (!process_copy_out(lpSystemInfo, &info, sizeof(info))) {
        process_abort("GetSystemInfo");
    }
}

static SIZE_T reserved_bytes(const RegionMap *map)
{
    SIZE_T total = 0;

    for (size_t i = 0; i < map->regions_capacity; i++) {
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
    AddressSpace *space = process_address_space();
    SIZE_T total = (SIZE_T) phys_usable_bytes(space->allocator);
    SIZE_T available = (SIZE_T) frame_free_count(space->allocator) * VM_PAGE_SIZE;
    SIZE_T arena = VM_SHARED_BASE - VM_USER_BASE;

    /* In KiB, so the percentage fits 32 bits without a 64-bit division. */
    uint32_t total_kib = total / 1024;
    uint32_t used_kib = total_kib - available / 1024;

    MEMORYSTATUS status;

    memset(&status, 0, sizeof(status));

    status.dwLength = sizeof(MEMORYSTATUS);
    status.dwMemoryLoad = total_kib != 0 ? used_kib * 100 / total_kib : 0;
    status.dwTotalPhys = total;
    status.dwAvailPhys = available;
    status.dwTotalPageFile = total;
    status.dwAvailPageFile = available;
    status.dwTotalVirtual = arena;
    status.dwAvailVirtual = arena - reserved_bytes(&space->regions);

    if (!process_copy_out(lpBuffer, &status, sizeof(status))) {
        process_abort("GlobalMemoryStatus");
    }
}

/*
 * Whether the program may use a range at this moment, read from its page
 * tables: a length of 0 is never bad, and NULL, the shared arena, system
 * memory and a range running into a page it may not touch are (Q42SYS bad).
 * The answer is about now only, as Windows 95's is.
 */
BOOL WINAPI k32_IsBadReadPtr(const void *lp, DWORD ucb)
{
    return ucb != 0 && !process_user_readable(lp, ucb);
}

BOOL WINAPI k32_IsBadWritePtr(void *lp, DWORD ucb)
{
    return ucb != 0 && !process_user_writable(lp, ucb);
}

/* Code is readable memory: a function of the program's own is good, NULL is not (Q42SYS code). */
BOOL WINAPI k32_IsBadCodePtr(const void *lpfn)
{
    return !process_user_readable(lpfn, 1);
}

/* As IsBadReadPtr, but the range ends at the string's terminator if it comes first (Q42SYS bad). */
BOOL WINAPI k32_IsBadStringPtrA(const char *lpsz, UINT ucchMax)
{
    return !process_user_string_readable(lpsz, ucchMax);
}

/* What one pass of RtlMoveMemory carries, within the kernel stack's budget for an array. */
#define MOVE_WINDOW_SIZE 256U

/*
 * A range the program cannot reach is a fault in the program on Windows 95;
 * here it ends the process before anything moves. The bytes go through a small
 * window, from the end when the destination overlaps the source from above, so
 * an overlapping move comes out as memmove's would (Q42SYS move).
 */
void WINAPI k32_RtlMoveMemory(void *Destination, const void *Source, DWORD Length)
{
    uint8_t window[MOVE_WINDOW_SIZE];
    uint32_t to = (uint32_t) (uintptr_t) Destination;
    uint32_t from = (uint32_t) (uintptr_t) Source;
    bool backwards = to > from && to - from < Length;

    if (!process_user_readable(Source, Length) || !process_user_writable(Destination, Length)) {
        process_abort("RtlMoveMemory");
    }

    for (uint32_t done = 0; done < Length;) {
        uint32_t chunk = Length - done < MOVE_WINDOW_SIZE ? Length - done : MOVE_WINDOW_SIZE;
        uint32_t offset = backwards ? Length - done - chunk : done;

        if (!process_copy_in(window, (const uint8_t *) Source + offset, chunk) ||
            !process_copy_out((uint8_t *) Destination + offset, window, chunk)) {
            process_abort("RtlMoveMemory");
        }

        done += chunk;
    }
}

/*
 * A range the program cannot write ends the process here, as RtlMoveMemory's
 * does, before anything is cleared.
 */
void WINAPI k32_RtlZeroMemory(void *Destination, DWORD Length)
{
    static const uint8_t zeros[MOVE_WINDOW_SIZE];

    if (!process_user_writable(Destination, Length)) {
        process_abort("RtlZeroMemory");
    }

    for (uint32_t done = 0; done < Length;) {
        uint32_t chunk = Length - done < MOVE_WINDOW_SIZE ? Length - done : MOVE_WINDOW_SIZE;

        if (!process_copy_out((uint8_t *) Destination + done, zeros, chunk)) {
            process_abort("RtlZeroMemory");
        }

        done += chunk;
    }
}
