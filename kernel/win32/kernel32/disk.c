/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: these are the entry points a PE32 binary calls, so they keep
 * the Windows names, casing and parameter names the image was compiled against
 * (AVMCCS-S001, ADR-016).
 *
 * The disk a C runtime asks about, before there is one (ADR-110, ADR-156):
 * drive C: with an empty root, which is the current directory and stays so.
 * What exists answers as Windows 95 did on Q56DIR's disk; anything else is
 * missing, the way a name Q56DIR made up was, and nothing is created. A
 * drive a file system's server offers answers for itself (ADR-178).
 */

#include "kernel32.h"

#include "calendar.h"
#include "file_path.h"
#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "volume.h"

#define CURRENT_DIRECTORY K32_CURRENT_DIRECTORY
#define DRIVE_C_BIT 0x00000004U

#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U

#define ERROR_BUFFER_OVERFLOW 111
#define ERROR_BAD_PATHNAME 161

/* DOS's first day, 1980-01-01, as FAT stamps it. */
#define DOS_FIRST_DATE 0x0021U

/* A full path's name without its drive fits a request's. */
_Static_assert(FS_NAME_SIZE >= FILE_PATH_MAX - 2, "a request holds any resolved name");

static char name_copy[FILE_PATH_MAX];
static char full_copy[FILE_PATH_MAX];

typedef enum
{
    PathRefused,
    PathEmpty,
    PathRoot,
    PathInRoot,
    PathDeeper
} path_kind_t;

/* Where a name points: the root itself, a name in it, or one below a directory that is not there.
 */
static path_kind_t resolve(const char *name)
{
    int32_t part;

    if (name == NULL || process_user_string(name_copy, sizeof(name_copy), name) != UserAccessOk) {
        return PathRefused;
    }

    switch (file_path_full(CURRENT_DIRECTORY, name_copy, full_copy, &part)) {
    case FilePathEmpty:
        return PathEmpty;
    case FilePathTooLong:
        return PathRefused;
    case FilePathOk:
    default:
        break;
    }
    if ((full_copy[0] | 0x20) != 'c') {
        return PathDeeper;
    }
    if (full_copy[3] == '\0') {
        return PathRoot;
    }

    for (uint32_t i = 3; full_copy[i] != '\0'; i++) {
        if (full_copy[i] == '\\' && full_copy[i + 1] != '\0') {
            return PathDeeper;
        }
    }

    return PathInRoot;
}

/*
 * What a missing name is, as Q56DIR's answers say: a name in an existing
 * directory is not found (2), one in a directory that is not there is a
 * path not found (3), and an empty name a bad path name (161).
 */
static DWORD missing(path_kind_t kind)
{
    switch (kind) {
    case PathEmpty:
        return ERROR_BAD_PATHNAME;
    case PathInRoot:
        return ERROR_FILE_NOT_FOUND;
    case PathRefused:
        return ERROR_INVALID_PARAMETER;
    case PathRoot:
    case PathDeeper:
    default:
        return ERROR_PATH_NOT_FOUND;
    }
}

/* The drive letters there are; only C: (PROVISIONAL: the reference machine had more). */
DWORD WINAPI k32_GetLogicalDrives(void)
{
    return DRIVE_C_BIT;
}

DWORD WINAPI k32_GetDriveTypeA(const char *lpRootPathName)
{
    char root[2];

    /* NULL is the current directory's drive. */
    if (lpRootPathName == NULL) {
        return DRIVE_FIXED;
    }
    if (!process_copy_in(&root[0], lpRootPathName, 1) || root[0] == '\0' ||
        !process_copy_in(&root[1], lpRootPathName + 1, 1)) {
        return DRIVE_NO_ROOT_DIR;
    }

    return (root[0] | 0x20) == 'c' && root[1] == ':' ? DRIVE_FIXED : DRIVE_NO_ROOT_DIR;
}

/*
 * A drive that holds nothing and has no room (PROVISIONAL: what a program
 * makes of a 0-byte disk is its own business; the geometry is a common one).
 */
BOOL WINAPI k32_GetDiskFreeSpaceA(const char *lpRootPathName, DWORD *lpSectorsPerCluster,
                                  DWORD *lpBytesPerSector, DWORD *lpNumberOfFreeClusters,
                                  DWORD *lpTotalNumberOfClusters)
{
    const DWORD answers[4] = {8, 512, 0, 0};
    DWORD *const outs[4] = {lpSectorsPerCluster, lpBytesPerSector, lpNumberOfFreeClusters,
                            lpTotalNumberOfClusters};

    if (k32_GetDriveTypeA(lpRootPathName) != DRIVE_FIXED) {
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }
    for (uint32_t i = 0; i < 4; i++) {
        if (outs[i] != NULL && !process_copy_out(outs[i], &answers[i], sizeof(answers[i]))) {
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * Q56DIR cwd_null and cwd_small: a buffer too small for the directory gets
 * nothing, and the answer is the size it needs, its NUL counted, with error
 * 111.
 */
DWORD WINAPI k32_GetCurrentDirectoryA(DWORD nBufferLength, char *lpBuffer)
{
    DWORD length = sizeof(CURRENT_DIRECTORY) - 1;

    if (nBufferLength < length + 1) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return length + 1;
    }
    if (!process_copy_out(lpBuffer, CURRENT_DIRECTORY, length + 1)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return length;
}

/* Only the root can be made current, under any spelling (Q56DIR cd_slash, cd_dot, cd_drive). */
BOOL WINAPI k32_SetCurrentDirectoryA(const char *lpPathName)
{
    path_kind_t kind = resolve(lpPathName);

    if (kind == PathRoot) {
        return TRUE;
    }
    thread_set_last_error(kind == PathInRoot ? ERROR_FILE_NOT_FOUND : missing(kind));

    return FALSE;
}

/*
 * Q56DIR full: the path is joined and resolved without asking the disk. A
 * buffer too small gets nothing and the size it needs, with error 111.
 */
DWORD WINAPI k32_GetFullPathNameA(const char *lpFileName, DWORD nBufferLength, char *lpBuffer,
                                  char **lpFilePart)
{
    int32_t part;
    DWORD length;

    if (lpFileName == NULL ||
        process_user_string(name_copy, sizeof(name_copy), lpFileName) != UserAccessOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }
    switch (file_path_full(CURRENT_DIRECTORY, name_copy, full_copy, &part)) {
    case FilePathEmpty:
        thread_set_last_error(ERROR_BAD_PATHNAME);
        return 0;
    case FilePathTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    case FilePathOk:
    default:
        break;
    }

    length = (DWORD) strlen(full_copy);
    if (nBufferLength < length + 1) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return length + 1;
    }
    if (!process_copy_out(lpBuffer, full_copy, length + 1)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }
    if (lpFilePart != NULL) {
        char *at = part < 0 ? NULL : lpBuffer + part;

        if (!process_copy_out(lpFilePart, &at, sizeof(at))) {
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }
    }

    return length;
}

static DWORD attributes_of(path_kind_t kind)
{
    if (kind == PathRoot) {
        return FILE_ATTRIBUTE_DIRECTORY;
    }
    thread_set_last_error(missing(kind));

    return INVALID_FILE_ATTRIBUTES;
}

/*
 * The moment a request is asked, as FAT stamps it (fs_protocol.h): the
 * clock's local time, or DOS's first day for a clock past FAT's years
 * (PROVISIONAL).
 */
static void stamp_request(FsSlot *slot)
{
    SYSTEMTIME now;
    CalendarDosStamp stamp = {DOS_FIRST_DATE, 0, 0};

    kernel32_local_time(&now);

    CalendarTime moment = {now.wYear, now.wMonth,  now.wDayOfWeek, now.wDay,
                           now.wHour, now.wMinute, now.wSecond,    now.wMilliseconds};

    if (!calendar_to_dos(&moment, &stamp)) {
        stamp.date = DOS_FIRST_DATE;
        stamp.time = 0;
        stamp.hundredths = 0;
    }
    slot->dos_date = stamp.date;
    slot->dos_time = stamp.time;
    slot->hundredths = stamp.hundredths;
}

/*
 * A drive whose server ended before it answered is not ready (PROVISIONAL:
 * Windows 95's answer for a drive with no medium in it, not measured).
 */
DWORD WINAPI k32_GetFileAttributesA(const char *lpFileName)
{
    path_kind_t kind = resolve(lpFileName);
    char path[FILE_PATH_MAX];
    volume_result_t result;

    if (kind == PathRefused || kind == PathEmpty) {
        return attributes_of(kind);
    }

    /* Another thread's call may resolve a name of its own while this one waits. */
    memcpy(path, full_copy, strlen(full_copy) + 1);

    FsSlot *slot = volume_begin((uint8_t) path[0], &result);

    if (slot == NULL) {
        if (result == VolumeNone) {
            return attributes_of(kind);
        }
        thread_set_last_error(ERROR_NOT_READY);
        return INVALID_FILE_ATTRIBUTES;
    }

    slot->op = FS_OP_ATTRIBUTES;
    stamp_request(slot);
    memcpy(slot->name, path + 2, strlen(path + 2) + 1);

    DWORD attributes = INVALID_FILE_ATTRIBUTES;
    DWORD error = ERROR_NOT_READY;

    if (volume_ask(slot) == VolumeAnswered) {
        error = slot->error;
        if (error == ERROR_SUCCESS) {
            attributes = slot->results[0];
        }
    }
    volume_end(slot);

    if (attributes == INVALID_FILE_ATTRIBUTES) {
        thread_set_last_error(error);
    }

    return attributes;
}

/* The root's attributes are not a program's to change (PROVISIONAL). */
BOOL WINAPI k32_SetFileAttributesA(const char *lpFileName, DWORD dwFileAttributes)
{
    path_kind_t kind = resolve(lpFileName);

    (void) dwFileAttributes;

    thread_set_last_error(kind == PathRoot ? ERROR_ACCESS_DENIED : missing(kind));

    return FALSE;
}

/* Creating is refused (ADR-110); a parent that is not there is a path not found (Q56DIR
 * mk_noparent). */
BOOL WINAPI k32_CreateDirectoryA(const char *lpPathName, void *lpSecurityAttributes)
{
    path_kind_t kind = resolve(lpPathName);

    (void) lpSecurityAttributes;

    if (kind == PathRoot) {
        thread_set_last_error(ERROR_ALREADY_EXISTS);
    } else if (kind == PathInRoot) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    } else {
        thread_set_last_error(missing(kind));
    }

    return FALSE;
}

/* Q56DIR rm_missing: a directory that is not there is a path not found; the root is in use. */
BOOL WINAPI k32_RemoveDirectoryA(const char *lpPathName)
{
    path_kind_t kind = resolve(lpPathName);

    thread_set_last_error(kind == PathRoot     ? ERROR_ACCESS_DENIED
                          : kind == PathInRoot ? ERROR_PATH_NOT_FOUND
                                               : missing(kind));

    return FALSE;
}

BOOL WINAPI k32_MoveFileA(const char *lpExistingFileName, const char *lpNewFileName)
{
    path_kind_t kind = resolve(lpExistingFileName);

    (void) lpNewFileName;

    thread_set_last_error(kind == PathRoot ? ERROR_ACCESS_DENIED : missing(kind));

    return FALSE;
}

/* No search is ever started (ADR-110), so there is none to go on with. */
BOOL WINAPI k32_FindNextFileA(DWORD hFindFile, void *lpFindFileData)
{
    (void) hFindFile;
    (void) lpFindFileData;

    thread_set_last_error(ERROR_INVALID_HANDLE);

    return FALSE;
}
