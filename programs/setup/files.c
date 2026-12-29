/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "files.h"

#include "dos/setup_paths.h"

BOOL setup_file_exists(const char *path)
{
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

BOOL setup_file_make_folders(const char *path)
{
    char folder[SETUP_PATH_SIZE];

    for (DWORD at = 3; path[at] != '\0'; at++) {
        if (path[at] != '\\') {
            continue;
        }
        for (DWORD i = 0; i < at; i++) {
            folder[i] = path[i];
        }
        folder[at] = '\0';
        if (!setup_file_exists(folder) && !CreateDirectoryA(folder, 0)) {
            return FALSE;
        }
    }

    return TRUE;
}

BYTE *setup_file_read(const char *path, DWORD *length)
{
    HANDLE file = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING,
                              FILE_ATTRIBUTE_NORMAL, 0);
    DWORD size;
    DWORD got = 0;
    BYTE *bytes;
    BOOL read;

    if (file == INVALID_HANDLE_VALUE) {
        return 0;
    }
    size = GetFileSize(file, 0);
    bytes = size == INVALID_FILE_SIZE
                ? 0
                : VirtualAlloc(0, size + 1, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    read = bytes != 0 && (size == 0 || ReadFile(file, bytes, size, &got, 0)) && got == size;
    CloseHandle(file);
    if (!read) {
        setup_file_release(bytes);
        return 0;
    }
    *length = size;

    return bytes;
}

void setup_file_release(BYTE *bytes)
{
    if (bytes != 0) {
        VirtualFree(bytes, 0, MEM_RELEASE);
    }
}

static BOOL write_out(const char *path, DWORD disposition, const void *bytes, DWORD length)
{
    HANDLE file = CreateFileA(path, GENERIC_WRITE, 0, 0, disposition, FILE_ATTRIBUTE_NORMAL, 0);
    DWORD written = 0;
    BOOL wrote;

    if (file == INVALID_HANDLE_VALUE) {
        return FALSE;
    }
    SetFilePointer(file, 0, 0, FILE_END);
    wrote = length == 0 || (WriteFile(file, bytes, length, &written, 0) && written == length);

    return CloseHandle(file) && wrote;
}

BOOL setup_file_write(const char *path, const void *bytes, DWORD length)
{
    return write_out(path, CREATE_ALWAYS, bytes, length);
}

BOOL setup_file_append(const char *path, const void *bytes, DWORD length)
{
    return write_out(path, OPEN_EXISTING, bytes, length);
}

BOOL setup_file_put_aside(const char *path)
{
    char aside[SETUP_PATH_SIZE];

    if (!setup_file_exists(path)) {
        return TRUE;
    }
    if (!setup_paths_aside(path, aside, SETUP_PATH_SIZE)) {
        return FALSE;
    }
    if (setup_paths_copy(true, setup_file_exists(aside) != FALSE) != SetupCopyAside) {
        return TRUE;
    }

    return setup_file_make_folders(aside) && MoveFileA(path, aside);
}
