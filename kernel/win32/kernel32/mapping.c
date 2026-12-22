/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "kernel32.h"

#include "file.h"
#include "file_object.h"
#include "frames.h"
#include "handle_table.h"
#include "libk.h"
#include "paging.h"
#include "panic.h"
#include "physmap.h"
#include "process.h"
#include "shared_objects.h"
#include "shared_views.h"
#include "thread.h"
#include "user_access.h"
#include "vm.h"
#include "volume.h"

/*
 * File mappings, Windows 95's way of sharing memory and of reading a file as
 * memory: the pages of one sit at one place in the shared window, in tables
 * every process shares, so every view of it is at that address and sees the
 * same bytes (ADR-159). A mapping of a file takes the file's bytes when it is
 * made, holds the open it was made from, and writes back what was written
 * through it; whether a page was read or written is the processor's own mark
 * in that one shared entry (ADR-201).
 */

/* The protection is the low byte; SEC_ flags above it change nothing for memory alone. */
#define PROTECTION_MASK 0xFFU
#define FILE_MAP_COPY 0x0001U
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

/* A page of a mapping as the kernel reaches it: through the direct map, which marks nothing. */
static uint8_t *page_bytes(const SharedMapping *mapping, uint32_t page)
{
    uint32_t pa = 0;

    vm_lookup(paging_kernel_space(), mapping->base + page * VM_PAGE_SIZE, &pa, NULL);

    return phys_to_virt(pa);
}

void kernel32_mapping_teardown(SharedObject *object)
{
    if (object->type != SharedObjectMapping) {
        return;
    }

    SharedMapping *mapping = &object->as.mapping;
    VmSpace *kernel = paging_kernel_space();

    if (mapping->file != NULL) {
        file_object_release(mapping->file);
        mapping->file = NULL;
    }

    if (mapping->base == 0) {
        return;
    }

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
 * Q70FIO r_wc and Q74MAP prot: every protection a view can be had through.
 * The PAGE_EXECUTE ones give read views (PROVISIONAL for memory alone).
 */
static bool known_protection(uint32_t protection)
{
    switch (protection) {
    case PAGE_READONLY:
    case PAGE_READWRITE:
    case PAGE_WRITECOPY:
    case PAGE_EXECUTE:
    case PAGE_EXECUTE_READ:
    case PAGE_EXECUTE_READWRITE:
        return true;
    default:
        return false;
    }
}

/* PAGE_WRITECOPY's pages take a FILE_MAP_COPY view's writes, so they are writable too. */
static bool pages_writable(uint32_t protection)
{
    return protection == PAGE_READWRITE || protection == PAGE_WRITECOPY;
}

/*
 * The pages are made with the mapping, zeroed, in the window's own tables:
 * every one of those was made at boot, and one made now would be missing
 * from the directories of the processes already running. Their entries never
 * change after, so the processor's marks on them stay what the views did.
 */
static bool make_pages(SharedMapping *mapping)
{
    VmSpace *kernel = paging_kernel_space();
    uint32_t flags = VmPageUser | (pages_writable(mapping->protection) ? VmPageWritable : 0U);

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

/*
 * Q70FIO's map phase: the handle must read, and write as well for
 * PAGE_READWRITE (87 otherwise, r_rw, w_*); size 0 is the file's size, and
 * an empty file is refused with 1006 (empty0); a larger size grows the file
 * through a handle that writes and is refused with 5 through one that does
 * not, the file's size kept (grow, grow_ro). A size past 4 GiB is refused
 * as the window refuses one (PROVISIONAL).
 */
static DWORD size_from_file(FileObject *file, uint32_t protection, DWORD size_high,
                            uint32_t *size_inout, uint32_t *file_size_out)
{
    uint32_t file_size;

    if (!file->readable || (protection == PAGE_READWRITE && !file->writable)) {
        return ERROR_INVALID_PARAMETER;
    }
    if (size_high != 0) {
        return ERROR_NOT_ENOUGH_MEMORY;
    }

    DWORD error = kernel32_file_length(file, &file_size);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    if (*size_inout == 0) {
        if (file_size == 0) {
            return ERROR_FILE_INVALID;
        }
        *size_inout = file_size;
    } else if (*size_inout > file_size) {
        if (!file->writable) {
            return ERROR_ACCESS_DENIED;
        }
        error = kernel32_file_resize(file, *size_inout);
        if (error != ERROR_SUCCESS) {
            return error;
        }
        file_size = *size_inout;
    }
    *file_size_out = file_size;

    return ERROR_SUCCESS;
}

/* Another live mapping of the same open, whose pages a new one starts from. */
static const SharedObject *sibling_of(const SharedObject *object, const FileObject *file)
{
    const SharedObject *other = NULL;

    while ((other = shared_objects_next(shared_objects_machine(), SharedObjectMapping, other)) !=
           NULL) {
        if (other != object && other->as.mapping.file == file && other->as.mapping.base != 0) {
            return other;
        }
    }

    return NULL;
}

/*
 * Each page takes the file's bytes as the open's other mappings show them,
 * a view's unflushed writes included (Q74MAP twomaps), else as the file has
 * them, a page a request; past the file's end the page stays zero.
 */
static DWORD fill(SharedObject *object, uint32_t file_size)
{
    SharedMapping *mapping = &object->as.mapping;
    const SharedObject *sibling = sibling_of(object, mapping->file);

    for (uint32_t page = 0; page < mapping->pages; page++) {
        uint32_t offset = page * VM_PAGE_SIZE;

        if (offset >= file_size) {
            break;
        }

        uint32_t count = file_size - offset < VM_PAGE_SIZE ? file_size - offset : VM_PAGE_SIZE;
        uint8_t *bytes = page_bytes(mapping, page);

        if (sibling != NULL && page < sibling->as.mapping.pages) {
            memcpy(bytes, page_bytes(&sibling->as.mapping, page), count);
            continue;
        }

        uint32_t got;
        DWORD error = kernel32_file_read_at(mapping->file, offset, bytes, count, &got);

        if (error != ERROR_SUCCESS) {
            return error;
        }
    }

    return ERROR_SUCCESS;
}

/*
 * Windows 95 fills a page at its first use, a read included, and never again
 * (Q74MAP fill): bytes written to the file before then are in the page, and
 * none after. A page is filled when its mapping is made instead, and takes
 * each write until the processor first marks it.
 */
void kernel32_mappings_patch(FileObject *file, uint32_t where, const void *bytes, uint32_t count,
                             const SharedObject *except)
{
    const SharedObject *object = NULL;
    uint32_t end = where + count < where ? 0xFFFFFFFFU : where + count;

    while ((object = shared_objects_next(shared_objects_machine(), SharedObjectMapping, object)) !=
           NULL) {
        const SharedMapping *mapping = &object->as.mapping;
        uint32_t limit = mapping->pages * VM_PAGE_SIZE;

        if (object == except || mapping->file != file || mapping->base == 0) {
            continue;
        }

        for (uint32_t at = where; at < end && at < limit;) {
            uint32_t page = at / VM_PAGE_SIZE;
            uint32_t page_end = (page + 1U) * VM_PAGE_SIZE;
            uint32_t stop = end < page_end ? end : page_end;

            if ((vm_marks(paging_kernel_space(), mapping->base + page * VM_PAGE_SIZE) &
                 VmMarkAccessed) == 0) {
                memcpy(page_bytes(mapping, page) + (at - page * VM_PAGE_SIZE),
                       (const uint8_t *) bytes + (at - where), stop - at);
            }
            at = stop;
        }
    }
}

/*
 * The pages in [from, to) written since their last write-back go to the file
 * whole, as far as the file reaches then (Q74MAP tail), and into its other
 * mappings' untouched pages. Each mark is cleared before its page goes, so a
 * write meanwhile marks it again. Only a PAGE_READWRITE mapping of a file
 * writes back: a FILE_MAP_COPY view's writes never reach the file (Q74MAP
 * copy), and the PAGE_EXECUTE ones have none. The caller holds the mapping.
 */
static DWORD write_back(SharedObject *object, uint32_t from, uint32_t to)
{
    SharedMapping *mapping = &object->as.mapping;
    VmSpace *space = paging_kernel_space();
    uint32_t file_size;

    if (mapping->file == NULL || mapping->protection != PAGE_READWRITE || from >= to) {
        return ERROR_SUCCESS;
    }

    DWORD error = kernel32_file_length(mapping->file, &file_size);

    if (error != ERROR_SUCCESS) {
        return error;
    }

    for (uint32_t page = (from - mapping->base) / VM_PAGE_SIZE;
         page < mapping->pages && mapping->base + page * VM_PAGE_SIZE < to; page++) {
        uint32_t va = mapping->base + page * VM_PAGE_SIZE;
        uint32_t offset = page * VM_PAGE_SIZE;

        if (offset >= file_size || (vm_marks(space, va) & VmMarkDirty) == 0) {
            continue;
        }

        uint32_t count = file_size - offset < VM_PAGE_SIZE ? file_size - offset : VM_PAGE_SIZE;
        const uint8_t *bytes = page_bytes(mapping, page);

        vm_clear_dirty(space, va);
        error = kernel32_file_write_at(mapping->file, offset, bytes, count);
        if (error != ERROR_SUCCESS) {
            vm_mark_used(space, va, true);
            return error;
        }
        kernel32_mappings_patch(mapping->file, offset, bytes, count, object);
    }

    return ERROR_SUCCESS;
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
 * (Q42SYS anon, named), and a size of 0 is refused with 87 (anon_zero). A
 * mapping of a file holds the handle's own open, so that closing the handle
 * leaves the file held (Q74MAP held), and is filled before any handle names
 * it. A handle that is no file's is refused with 6, a device's or a search's
 * too (PROVISIONAL), and a full window as memory is (PROVISIONAL).
 */
DWORD WINAPI k32_CreateFileMappingA(DWORD hFile, const void *lpFileMappingAttributes,
                                    DWORD flProtect, DWORD dwMaximumSizeHigh,
                                    DWORD dwMaximumSizeLow, const char *lpName)
{
    char name[SHARED_OBJECT_NAME_SIZE];
    uint32_t protection = flProtect & PROTECTION_MASK;
    uint32_t size = dwMaximumSizeLow;
    uint32_t file_size = 0;
    FileObject *file = NULL;
    SharedObject *object;
    bool existed;

    if (!copy_name(lpName, name)) {
        return 0;
    }

    if (hFile != INVALID_HANDLE_VALUE) {
        file = kernel32_file_of(hFile);
        if (file == NULL || file->device != FILE_DEVICE_NONE || file->search) {
            thread_set_last_error(ERROR_INVALID_HANDLE);
            return 0;
        }
    }

    if (!known_protection(protection)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    /* Q111LOCK map: a volume locked at level 1 may let no file be mapped (ADR-602). */
    if (file != NULL && !volume_map_allowed(file->drive)) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return 0;
    }

    if (file != NULL) {
        DWORD error = size_from_file(file, protection, dwMaximumSizeHigh, &size, &file_size);

        if (error != ERROR_SUCCESS) {
            thread_set_last_error(error);
            return 0;
        }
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

        if (dwMaximumSizeHigh != 0 || size == 0 ||
            !shared_views_reserve(shared_views_machine(), size, &base)) {
            shared_objects_release(shared_objects_machine(), object);
            thread_set_last_error(dwMaximumSizeHigh == 0 && size == 0 ? ERROR_INVALID_PARAMETER
                                                                      : ERROR_NOT_ENOUGH_MEMORY);
            return 0;
        }

        mapping->base = base;
        mapping->size = size;
        mapping->pages = (size + VM_PAGE_SIZE - 1U) / VM_PAGE_SIZE;
        mapping->protection = protection;
        mapping->copied = false;
        mapping->file = NULL;

        if (!make_pages(mapping)) {
            shared_objects_release(shared_objects_machine(), object);
            thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
            return 0;
        }

        if (file != NULL) {
            file_object_hold(file);
            mapping->file = file;

            /* No handle names it yet: a thread ended while it is filled gives it back. */
            thread_current()->wait.mapping = object;
            DWORD error = fill(object, file_size);
            thread_current()->wait.mapping = NULL;

            if (error != ERROR_SUCCESS) {
                shared_objects_release(shared_objects_machine(), object);
                thread_set_last_error(error);
                return 0;
            }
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
 * one address). Q74MAP offsets, for memory alone too: an offset off the
 * granules is 87, NT's 1132 being no answer of Windows 95's; one at or past
 * the end, or a view reaching past it, is 8. Q74MAP prot: FILE_MAP_WRITE
 * needs PAGE_READWRITE (87); FILE_MAP_COPY works on PAGE_WRITECOPY, and on
 * the protections FILE_MAP_WRITE works on (PROVISIONAL).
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

    SharedMapping *mapping = &object->as.mapping;

    if (dwFileOffsetLow % SHARED_VIEWS_GRANULE != 0) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if (dwFileOffsetHigh != 0 || dwFileOffsetLow >= mapping->size ||
        dwNumberOfBytesToMap > mapping->size - dwFileOffsetLow) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    if ((dwDesiredAccess & FILE_MAP_WRITE) != 0 && mapping->protection != PAGE_READWRITE) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }

    if ((dwDesiredAccess & (FILE_MAP_WRITE | FILE_MAP_COPY)) == FILE_MAP_COPY) {
        if (!pages_writable(mapping->protection)) {
            thread_set_last_error(ERROR_INVALID_PARAMETER);
            return 0;
        }
        mapping->copied = true;
    }

    uint32_t address = mapping->base + dwFileOffsetLow;
    uint32_t length =
        dwNumberOfBytesToMap != 0 ? dwNumberOfBytesToMap : mapping->size - dwFileOffsetLow;

    shared_objects_hold(object);
    if (!shared_views_add(shared_views_machine(), current_pid(), address, length, object)) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return 0;
    }

    return address;
}

/*
 * Any address inside a view flushes, its length 0 meaning the view's end
 * and one past the end refused with 487 (Q74MAP answers flush_*); an address
 * in no view of the process is refused the same way. A view of memory alone
 * has nothing to write back, and says so with TRUE (Q42SYS flush).
 */
BOOL WINAPI k32_FlushViewOfFile(const void *lpBaseAddress, DWORD dwNumberOfBytesToFlush)
{
    uint32_t address = (uint32_t) (uintptr_t) lpBaseAddress;
    const SharedView *view = shared_views_holding(shared_views_machine(), current_pid(), address);

    if (view == NULL || dwNumberOfBytesToFlush > view->address + view->length - address) {
        thread_set_last_error(ERROR_INVALID_ADDRESS);
        return FALSE;
    }

    SharedObject *object = view->mapping;
    uint32_t to = dwNumberOfBytesToFlush == 0 ? view->address + view->length
                                              : address + dwNumberOfBytesToFlush;

    /* Held across the waits, in case another thread unmaps the view meanwhile. */
    shared_objects_hold(object);
    DWORD error = write_back(object, address & ~(VM_PAGE_SIZE - 1U), to);
    shared_objects_release(shared_objects_machine(), object);

    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

/*
 * One view fewer at an address, and 487 once there are none (Q42SYS unmap2,
 * unmap1), or for an address inside a view (Q74MAP unmap_inside). The view's
 * writes reach the file first, its mapping's handle open or not (Q74MAP
 * unflushed unmapped, map_closed); closing the handle alone writes nothing.
 */
BOOL WINAPI k32_UnmapViewOfFile(const void *lpBaseAddress)
{
    uint32_t address = (uint32_t) (uintptr_t) lpBaseAddress;
    const SharedView *view = shared_views_holding(shared_views_machine(), current_pid(), address);

    if (view == NULL || view->address != address) {
        thread_set_last_error(ERROR_INVALID_ADDRESS);
        return FALSE;
    }

    SharedObject *object = view->mapping;
    uint32_t to = view->address + view->length;

    shared_objects_hold(object);
    (void) write_back(object, address, to);

    SharedObject *removed = shared_views_remove(shared_views_machine(), current_pid(), address);

    if (removed != NULL) {
        shared_objects_release(shared_objects_machine(), removed);
    }
    shared_objects_release(shared_objects_machine(), object);

    /* Another thread of the process may have unmapped it while the bytes went. */
    if (removed == NULL) {
        thread_set_last_error(ERROR_INVALID_ADDRESS);
        return FALSE;
    }

    return TRUE;
}

void kernel32_mappings_process_ended(uint32_t pid)
{
    SharedViews *views = shared_views_machine();

    for (uint32_t i = 0; i < SHARED_VIEWS_RECORDS; i++) {
        const SharedView *view = &views->views[i];

        if (view->count == 0 || view->pid != pid) {
            continue;
        }

        SharedObject *object = view->mapping;
        uint32_t from = view->address;
        uint32_t to = view->address + view->length;

        shared_objects_hold(object);
        (void) write_back(object, from, to);
        shared_objects_release(shared_objects_machine(), object);
    }
}

/*
 * Q74MAP query: a view's page is committed and private, its allocation the
 * view, with PAGE_NOACCESS as the allocation's protection; the page's own is
 * its mapping's, PAGE_READWRITE even through a read view, and PAGE_READONLY
 * for the others but a written PAGE_WRITECOPY one; the region runs to the
 * view's end.
 */
bool kernel32_mapping_query(uint32_t address, MEMORY_BASIC_INFORMATION *info)
{
    const SharedView *view = shared_views_holding(shared_views_machine(), current_pid(), address);

    if (view == NULL) {
        return false;
    }

    const SharedMapping *mapping = &view->mapping->as.mapping;
    uint32_t page = address & ~(VM_PAGE_SIZE - 1U);
    uint32_t end = view->address + ((view->length + VM_PAGE_SIZE - 1U) & ~(VM_PAGE_SIZE - 1U));
    bool writes = mapping->protection == PAGE_READWRITE ||
                  (mapping->protection == PAGE_WRITECOPY && mapping->copied);

    memset(info, 0, sizeof(*info));
    info->BaseAddress = (void *) (uintptr_t) page;
    info->AllocationBase = (void *) (uintptr_t) view->address;
    info->AllocationProtect = PAGE_NOACCESS;
    info->RegionSize = end - page;
    info->State = MEM_COMMIT;
    info->Protect = writes ? PAGE_READWRITE : PAGE_READONLY;
    info->Type = MEM_PRIVATE;

    return true;
}
