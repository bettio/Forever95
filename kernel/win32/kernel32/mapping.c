/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "frames.h"
#include "handle_table.h"
#include "paging.h"
#include "panic.h"
#include "process.h"
#include "shared_objects.h"
#include "shared_views.h"
#include "thread.h"
#include "user_access.h"
#include "vm.h"

/*
 * Anonymous file mappings, Windows 95's way of sharing memory: the pages of
 * one sit at one place in the shared arena, in tables every process shares,
 * so every view of it is at that address and sees the same bytes. A file
 * behind a mapping comes with the file system (T10).
 */

/* The protection is the low byte; SEC_ flags above it change nothing for memory alone. */
#define PROTECTION_MASK 0xFFU
#define FILE_MAP_WRITE 0x0002U

static uint32_t current_pid(void)
{
    return process_id(process_current());
}

/* A name is copied in before it is looked at; NULL is no name at all. */
static bool copy_name(const char *name, char copy[SHARED_OBJECT_NAME_SIZE])
{
    copy[0] = '\0';

    if (name == NULL) {
        return true;
    }

    switch (process_user_string(copy, SHARED_OBJECT_NAME_SIZE, name)) {
    case UserAccessOk:
        return true;
    case UserAccessTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return false;
    case UserAccessFault:
    default:
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }
}

void kernel32_mapping_teardown(SharedObject *object)
{
    if (object->type != SharedObjectMapping || object->as.mapping.base == 0) {
        return;
    }

    const SharedMapping *mapping = &object->as.mapping;
    VmSpace *kernel = paging_kernel_space();

    /* A mapping whose pages could not all be had is torn down with the ones it got. */
    for (uint32_t page = 0; page < mapping->pages; page++) {
        uint32_t pa;

        if (vm_unmap_page(kernel, mapping->base + page * VM_PAGE_SIZE, &pa) == VmOk) {
            frame_free(kernel->allocator, pa & ~(VM_PAGE_SIZE - 1U));
        }
    }

    shared_views_unreserve(shared_views_machine(), mapping->base, mapping->size);
}

/*
 * The pages are made with the mapping, zeroed, in the window's own tables:
 * every one of those was made at boot, and one made now would be missing
 * from the directories of the processes already running.
 */
static bool make_pages(SharedMapping *mapping)
{
    VmSpace *kernel = paging_kernel_space();
    uint32_t flags = VmPageUser | (mapping->writable ? VmPageWritable : 0U);

    for (uint32_t page = 0; page < mapping->pages; page++) {
        uint32_t va = mapping->base + page * VM_PAGE_SIZE;
        uint32_t frame;

        if ((vm_directory_flags(kernel, va) & VmPagePresent) == 0) {
            panic("a file mapping reached past the window's tables");
        }

        if (frame_alloc(kernel->allocator, &frame) != PhysOk) {
            return false;
        }

        if (vm_map_page(kernel, va, frame, flags) != VmOk) {
            frame_free(kernel->allocator, frame);
            return false;
        }
    }

    return true;
}

static uint32_t add_handle(SharedObject *object, bool inheritable)
{
    uint32_t handle = handle_table_add(process_handles(), Win32HandleMapping, object);

    if (handle == WIN32_HANDLE_NONE) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return handle;
    }
    handle_table_set_inheritable(process_handles(), handle, inheritable);

    return handle;
}

/*
 * A new mapping takes the lowest free run of granules and its pages; one
 * whose name is in use is opened again, the size and protection asked for
 * left aside, with 183 (Q42SYS named2). The last error is 0 otherwise
 * (Q42SYS anon, named), and a size of 0 is refused with 87 (anon_zero).
 * What a handle that is not a file, a size past 4 GiB or a full window
 * answer is PROVISIONAL.
 */
DWORD WINAPI k32_CreateFileMappingA(DWORD hFile, const void *lpFileMappingAttributes,
                                    DWORD flProtect, DWORD dwMaximumSizeHigh,
                                    DWORD dwMaximumSizeLow, const char *lpName)
{
    char name[SHARED_OBJECT_NAME_SIZE];
    uint32_t protection = flProtect & PROTECTION_MASK;
    SharedObject *object;
    bool existed;

    if (!copy_name(lpName, name)) {
        return 0;
    }

    if (hFile != INVALID_HANDLE_VALUE) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }

    if (protection != PAGE_READONLY && protection != PAGE_READWRITE &&
        protection != PAGE_WRITECOPY) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    switch (shared_objects_open(shared_objects_machine(), SharedObjectMapping, name, &object,
                                &existed)) {
    case SharedObjectsOk:
        break;
    case SharedObjectsWrongType:
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    case SharedObjectsNameTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    case SharedObjectsFull:
    default:
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    if (!existed) {
        SharedMapping *mapping = &object->as.mapping;
        uint32_t base;

        if (dwMaximumSizeHigh != 0 || dwMaximumSizeLow == 0 ||
            !shared_views_reserve(shared_views_machine(), dwMaximumSizeLow, &base)) {
            shared_objects_release(shared_objects_machine(), object);
            thread_set_last_error(dwMaximumSizeHigh == 0 && dwMaximumSizeLow == 0
                                      ? ERROR_INVALID_PARAMETER
                                      : ERROR_NOT_ENOUGH_MEMORY);
            return 0;
        }

        mapping->base = base;
        mapping->size = dwMaximumSizeLow;
        mapping->pages = (dwMaximumSizeLow + VM_PAGE_SIZE - 1U) / VM_PAGE_SIZE;
        mapping->writable = protection != PAGE_READONLY;

        if (!make_pages(mapping)) {
            shared_objects_release(shared_objects_machine(), object);
            thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
            return 0;
        }
    }

    uint32_t handle = add_handle(object, k32_inherit_requested(lpFileMappingAttributes));

    if (handle != WIN32_HANDLE_NONE) {
        thread_set_last_error(existed ? ERROR_ALREADY_EXISTS : ERROR_SUCCESS);
    }

    return handle;
}

/*
 * A name no mapping has is refused with 123, and a mapping found leaves the
 * last error alone (Q42SYS open, open_missing). Opening with no name at all
 * is refused as a bad parameter (PROVISIONAL).
 */
DWORD WINAPI k32_OpenFileMappingA(DWORD dwDesiredAccess, BOOL bInheritHandle, const char *lpName)
{
    char name[SHARED_OBJECT_NAME_SIZE];

    (void) dwDesiredAccess;

    if (lpName == NULL) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (!copy_name(lpName, name)) {
        return 0;
    }

    SharedObject *object = shared_objects_find(shared_objects_machine(), SharedObjectMapping, name);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_NAME);
        return 0;
    }

    return add_handle(object, bInheritHandle != FALSE);
}

/*
 * Every view of a mapping is at its one place, offset by a whole number of
 * granules; each is counted, and holds the mapping (Q42SYS anon: two views,
 * one address). Which offsets, lengths and access a view may ask for is
 * PROVISIONAL.
 */
DWORD WINAPI k32_MapViewOfFile(DWORD hFileMappingObject, DWORD dwDesiredAccess,
                               DWORD dwFileOffsetHigh, DWORD dwFileOffsetLow,
                               DWORD dwNumberOfBytesToMap)
{
    SharedObject *object =
        handle_table_find_object(process_handles(), hFileMappingObject, Win32HandleMapping);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }

    const SharedMapping *mapping = &object->as.mapping;

    if (dwFileOffsetHigh != 0 || dwFileOffsetLow >= mapping->size ||
        dwNumberOfBytesToMap > mapping->size - dwFileOffsetLow) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (dwFileOffsetLow % SHARED_VIEWS_GRANULE != 0) {
        thread_set_last_error(ERROR_MAPPED_ALIGNMENT);
        return 0;
    }

    if ((dwDesiredAccess & FILE_MAP_WRITE) != 0 && !mapping->writable) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
        return 0;
    }

    uint32_t address = mapping->base + dwFileOffsetLow;

    shared_objects_hold(object);
    if (!shared_views_add(shared_views_machine(), current_pid(), address, object)) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    return address;
}

/*
 * There is no file to write back to. Windows 95 answered with a value that
 * was not 0 (Q42SYS flush); an address in no view of the process is refused
 * as UnmapViewOfFile refuses one (PROVISIONAL).
 */
BOOL WINAPI k32_FlushViewOfFile(const void *lpBaseAddress, DWORD dwNumberOfBytesToFlush)
{
    (void) dwNumberOfBytesToFlush;

    if (shared_views_holding(shared_views_machine(), current_pid(),
                             (uint32_t) (uintptr_t) lpBaseAddress) == NULL) {
        thread_set_last_error(ERROR_INVALID_ADDRESS);
        return FALSE;
    }

    return TRUE;
}

/* One view fewer at an address, and 487 once there are none (Q42SYS unmap2, unmap1). */
BOOL WINAPI k32_UnmapViewOfFile(const void *lpBaseAddress)
{
    SharedObject *object = shared_views_remove(shared_views_machine(), current_pid(),
                                               (uint32_t) (uintptr_t) lpBaseAddress);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_ADDRESS);
        return FALSE;
    }

    shared_objects_release(shared_objects_machine(), object);

    return TRUE;
}
