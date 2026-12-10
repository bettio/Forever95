/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "dos_os.h"

#include "dll_stub.h"

#define STDERR_HANDLE 2U
/* The attributes a file can be made with, and those DOS reports (the directory's too). */
#define DOS_MADE_ATTRIBUTES 0x27U
#define DOS_ATTRIBUTES 0x37U
#define SEEK_FAILED 0xFFFFFFFFUL

bool dos_os_write(void *context, uint16_t handle, const uint8_t *bytes, uint32_t count,
                  uint32_t *written_out)
{
    const DosHandles *handles = context;
    DWORD written = 0;
    BOOL ok = WriteFile(handle == STDERR_HANDLE ? handles->error : handles->output, bytes, count,
                        &written, 0);

    *written_out = ok ? (uint32_t) written : 0;

    return ok != FALSE;
}

/* `DLL_STUB: DOS!...`, through the call our DLLs' stubs make (0xF024). */
void dos_os_stub(void *context, const char *name)
{
    unsigned long id = DLL_STUB_CALL;
    const char *argument = name;

    (void) context;
    __asm__ __volatile__("int $0x30" : "+a"(id), "+c"(argument) : : "edx", "memory");
}

/* DOS's error for the last Win32 one: below 100h the codes are DOS's own (PROVISIONAL past). */
static uint16_t last_error(void)
{
    DWORD error = GetLastError();

    return error != 0 && error < 0x100U ? (uint16_t) error : DOS_ERROR_ACCESS_DENIED;
}

/* 3Dh's sharing modes: compatibility and deny-none share all, the others what they leave. */
static DWORD sharing_of(uint8_t mode)
{
    switch ((mode >> 4) & 0x07U) {
    case 1:
        return 0;
    case 2:
        return FILE_SHARE_READ;
    case 3:
        return FILE_SHARE_WRITE;
    default:
        return FILE_SHARE_READ | FILE_SHARE_WRITE;
    }
}

uint32_t dos_os_file_open(void *context, const char *path, uint8_t how, uint8_t mode,
                          uint16_t attributes, uint16_t *error_out)
{
    static const DWORD accesses[3] = {GENERIC_READ, GENERIC_WRITE, GENERIC_READ | GENERIC_WRITE};
    DWORD creation = how == DosCreate      ? CREATE_ALWAYS
                     : how == DosCreateNew ? CREATE_NEW
                                           : OPEN_EXISTING;
    DWORD made = attributes & DOS_MADE_ATTRIBUTES;
    HANDLE file =
        CreateFileA(path, accesses[(mode & 0x07U) < 3U ? (mode & 0x07U) : 2U], sharing_of(mode), 0,
                    creation, made != 0 ? made : FILE_ATTRIBUTE_NORMAL, 0);

    (void) context;
    if (file == INVALID_HANDLE_VALUE) {
        *error_out = last_error();
        return 0;
    }

    return (uint32_t) file;
}

bool dos_os_file_read(void *context, uint32_t file, uint8_t *bytes, uint32_t count,
                      uint32_t *done_out, uint16_t *error_out)
{
    DWORD done = 0;

    (void) context;
    if (!ReadFile((HANDLE) file, bytes, count, &done, 0)) {
        *error_out = last_error();
        return false;
    }
    *done_out = done;

    return true;
}

bool dos_os_file_write(void *context, uint32_t file, const uint8_t *bytes, uint32_t count,
                       uint32_t *done_out, uint16_t *error_out)
{
    DWORD done = 0;

    (void) context;
    if (count == 0 ? !SetEndOfFile((HANDLE) file)
                   : !WriteFile((HANDLE) file, bytes, count, &done, 0)) {
        *error_out = last_error();
        return false;
    }
    *done_out = done;

    return true;
}

bool dos_os_file_seek(void *context, uint32_t file, int32_t distance, uint8_t origin,
                      uint32_t *position_out, uint16_t *error_out)
{
    DWORD position = SetFilePointer((HANDLE) file, distance, 0, origin);

    (void) context;
    if (position == SEEK_FAILED) {
        *error_out = last_error();
        return false;
    }
    *position_out = position;

    return true;
}

void dos_os_file_close(void *context, uint32_t file)
{
    (void) context;
    CloseHandle((HANDLE) file);
}

/* The last write's time, in local time as DOS keeps it. */
bool dos_os_file_time(void *context, uint32_t file, bool set, uint16_t *date, uint16_t *time,
                      uint16_t *error_out)
{
    FILETIME local;
    FILETIME written;
    WORD dos_date = *date;
    WORD dos_time = *time;
    BOOL ok;

    (void) context;
    if (set) {
        ok = DosDateTimeToFileTime(dos_date, dos_time, &local) &&
             LocalFileTimeToFileTime(&local, &written) &&
             SetFileTime((HANDLE) file, 0, 0, &written);
    } else {
        ok = GetFileTime((HANDLE) file, 0, 0, &written) &&
             FileTimeToLocalFileTime(&written, &local) &&
             FileTimeToDosDateTime(&local, &dos_date, &dos_time);
        *date = dos_date;
        *time = dos_time;
    }
    if (!ok) {
        *error_out = last_error();
    }

    return ok != FALSE;
}

bool dos_os_path_delete(void *context, const char *path, uint16_t *error_out)
{
    (void) context;
    if (!DeleteFileA(path)) {
        *error_out = last_error();
        return false;
    }

    return true;
}

bool dos_os_path_rename(void *context, const char *from, const char *to, uint16_t *error_out)
{
    (void) context;
    if (!MoveFileA(from, to)) {
        *error_out = last_error();
        return false;
    }

    return true;
}

bool dos_os_path_attributes(void *context, const char *path, bool set, uint16_t *attributes,
                            uint16_t *error_out)
{
    DWORD found;

    (void) context;
    if (set) {
        DWORD wanted = *attributes & DOS_MADE_ATTRIBUTES;

        if (!SetFileAttributesA(path, wanted != 0 ? wanted : FILE_ATTRIBUTE_NORMAL)) {
            *error_out = last_error();
            return false;
        }
        return true;
    }
    found = GetFileAttributesA(path);
    if (found == INVALID_FILE_ATTRIBUTES) {
        *error_out = last_error();
        return false;
    }
    *attributes = (uint16_t) (found & DOS_ATTRIBUTES);

    return true;
}

const DosOs dos_os = {
    .write = dos_os_write,
    .stub = dos_os_stub,
    .file_open = dos_os_file_open,
    .file_read = dos_os_file_read,
    .file_write = dos_os_file_write,
    .file_seek = dos_os_file_seek,
    .file_close = dos_os_file_close,
    .file_time = dos_os_file_time,
    .path_delete = dos_os_path_delete,
    .path_rename = dos_os_path_rename,
    .path_attributes = dos_os_path_attributes,
};
