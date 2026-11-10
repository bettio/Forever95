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
#include "file.h"
#include "file_path.h"
#include "handle_table.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "volume.h"

#define DRIVE_C_BIT 0x00000004U

#define DRIVE_NO_ROOT_DIR 1U
#define DRIVE_FIXED 3U

#define ERROR_BUFFER_OVERFLOW 111
#define ERROR_BAD_PATHNAME 161

/*
 * Q56DIR free: past 2 GB, Windows 95 OSR2 answers 64 sectors of 512 bytes a
 * cluster and 65526 clusters, the free ones capped the same: its FAT16-sized
 * answer. A smaller volume answers its own numbers (PROVISIONAL: one volume
 * measured, of 4 GiB and nearly empty).
 */
#define FREE_CAP_SECTORS 64U
#define FREE_CAP_BYTES_PER_SECTOR 512U
#define FREE_CAP_CLUSTERS 65526U
#define FREE_CAP_CLUSTER_BYTES (FREE_CAP_SECTORS * FREE_CAP_BYTES_PER_SECTOR)

/* The largest cluster and sector a FAT volume has. */
#define FREE_MAX_SECTORS 128U
#define FREE_MAX_BYTES_PER_SECTOR 4096U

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

    switch (file_path_full(process_current_directory(), name_copy, full_copy, &part)) {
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

typedef enum
{
    /* On no drive a server offers: ADR-110's rules answer. */
    NameUnserved,
    /* On a served drive, resolved. */
    NameServed,
    /* On a served drive, and refused before the disk, the error set. */
    NameRefused
} served_name_t;

/*
 * A name resolved against the current directory, and whether it is on a
 * drive a server offers. An empty name is 161 and one too long 206 there,
 * whatever the call (Q55FILE, Q56DIR, Q69NAME); a name the program cannot
 * be read from is left to the old rules.
 */
static served_name_t served_name(const char *name, char full[FILE_PATH_MAX], DWORD *error_out)
{
    char copy[FILE_PATH_MAX];
    int32_t part;
    user_access_result_t copied =
        name != NULL ? process_user_string(copy, sizeof(copy), name) : UserAccessFault;
    file_path_error_t resolved = FilePathTooLong;
    uint32_t letter = (uint8_t) process_current_directory()[0];

    if (copied == UserAccessFault) {
        return NameUnserved;
    }
    if (copied == UserAccessOk) {
        resolved = file_path_full(process_current_directory(), copy, full, &part);
        if (resolved == FilePathOk) {
            letter = (uint8_t) full[0];
        } else if (copy[0] != '\0' && copy[1] == ':') {
            letter = (uint8_t) copy[0];
        }
    } else if (process_copy_in(copy, name, 2) && copy[1] == ':') {
        letter = (uint8_t) copy[0];
    }
    if (!volume_exists(letter)) {
        return NameUnserved;
    }
    if (copied == UserAccessOk && copy[0] == '\0') {
        *error_out = ERROR_BAD_PATHNAME;
        return NameRefused;
    }
    if (copied == UserAccessTooLong || resolved == FilePathTooLong) {
        *error_out = ERROR_FILENAME_EXCED_RANGE;
        return NameRefused;
    }

    return NameServed;
}

/*
 * One request naming entries of a served drive, and its error: the server's,
 * or 21 when it is gone. The answer's first result goes to result_out.
 */
static DWORD ask_named(uint32_t op, const char *full, const char *full2, uint32_t argument,
                       uint32_t *result_out)
{
    volume_result_t result;
    FsSlot *slot = volume_begin((uint8_t) full[0], &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = op;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);
    if (full2 != NULL) {
        memcpy(slot->name2, full2 + 2, strlen(full2 + 2) + 1);
    }
    slot->arguments[0] = argument;

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (result_out != NULL) {
        *result_out = slot->results[0];
    }
    volume_end(slot);

    return error;
}

DWORD kernel32_served_attributes(const char *full, uint32_t *attributes_out)
{
    return ask_named(FS_OP_ATTRIBUTES, full, NULL, 0, attributes_out);
}

static BOOL answered(DWORD error)
{
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    return TRUE;
}

/* A directory's full path without the '\\' a name may end in, unless it is a root. */
static void drop_separator(char *full)
{
    size_t length = strlen(full);

    if (length > 3 && full[length - 1] == '\\') {
        full[length - 1] = '\0';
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

static BOOL put_free_space(DWORD *const outs[4], const DWORD answers[4])
{
    for (uint32_t i = 0; i < 4; i++) {
        if (outs[i] != NULL && !process_copy_out(outs[i], &answers[i], sizeof(answers[i]))) {
            thread_set_last_error(ERROR_NOACCESS);
            return FALSE;
        }
    }

    return TRUE;
}

/*
 * A drive nobody serves holds nothing and has no room (PROVISIONAL: what a
 * program makes of a 0-byte disk is its own business; the geometry is a
 * common one).
 */
static BOOL free_space_unserved(const char *root_name, DWORD *const outs[4])
{
    const DWORD answers[4] = {8, 512, 0, 0};

    if (k32_GetDriveTypeA(root_name) != DRIVE_FIXED) {
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return FALSE;
    }

    return put_free_space(outs, answers);
}

static bool power_of_two(uint32_t value)
{
    return value != 0 && (value & (value - 1)) == 0;
}

/* Clusters of cluster_bytes as the capped answer's clusters; both sizes are powers of two. */
static uint32_t in_capped_clusters(uint32_t clusters, uint32_t cluster_bytes)
{
    if (cluster_bytes < FREE_CAP_CLUSTER_BYTES) {
        return clusters / (FREE_CAP_CLUSTER_BYTES / cluster_bytes);
    }

    uint32_t factor = cluster_bytes / FREE_CAP_CLUSTER_BYTES;

    return clusters > UINT32_MAX / factor ? UINT32_MAX : clusters * factor;
}

static void cap_free_space(DWORD answers[4])
{
    uint32_t cluster_bytes = answers[0] * answers[1];

    if (in_capped_clusters(answers[3], cluster_bytes) <= FREE_CAP_CLUSTERS) {
        return;
    }

    uint32_t free_clusters = in_capped_clusters(answers[2], cluster_bytes);

    answers[0] = FREE_CAP_SECTORS;
    answers[1] = FREE_CAP_BYTES_PER_SECTOR;
    answers[2] = free_clusters < FREE_CAP_CLUSTERS ? free_clusters : FREE_CAP_CLUSTERS;
    answers[3] = FREE_CAP_CLUSTERS;
}

/* What a server answered is a FAT volume's geometry, with no more free clusters than clusters. */
static bool free_space_sane(const DWORD answers[4])
{
    return power_of_two(answers[0]) && answers[0] <= FREE_MAX_SECTORS && power_of_two(answers[1]) &&
           answers[1] <= FREE_MAX_BYTES_PER_SECTOR && answers[2] <= answers[3];
}

/* A root's first bytes, to its terminator; false for memory the program cannot read. */
static bool copy_root(const char *name, char root[4])
{
    for (uint32_t i = 0; i < 4; i++) {
        if (!process_copy_in(&root[i], name + i, 1)) {
            return false;
        }
        if (root[i] == '\0') {
            return true;
        }
    }

    return true;
}

/*
 * A drive a server offers answers by Q56DIR's rules: the root is NULL, the
 * current directory's drive, or "X:\" and nothing after it, else error 123;
 * an answer leaves the last error as it was.
 */
BOOL WINAPI k32_GetDiskFreeSpaceA(const char *lpRootPathName, DWORD *lpSectorsPerCluster,
                                  DWORD *lpBytesPerSector, DWORD *lpNumberOfFreeClusters,
                                  DWORD *lpTotalNumberOfClusters)
{
    DWORD *const outs[4] = {lpSectorsPerCluster, lpBytesPerSector, lpNumberOfFreeClusters,
                            lpTotalNumberOfClusters};
    char root[4] = {process_current_directory()[0], ':', '\\', '\0'};
    volume_result_t result;

    if (lpRootPathName != NULL && !copy_root(lpRootPathName, root)) {
        return free_space_unserved(lpRootPathName, outs);
    }
    if (!volume_exists((uint8_t) root[0])) {
        return free_space_unserved(lpRootPathName, outs);
    }
    if (root[1] != ':' || root[2] != '\\' || root[3] != '\0') {
        thread_set_last_error(ERROR_INVALID_NAME);
        return FALSE;
    }

    FsSlot *slot = volume_begin((uint8_t) root[0], &result);

    if (slot == NULL) {
        if (result == VolumeNone) {
            return free_space_unserved(lpRootPathName, outs);
        }
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }

    DWORD answers[4] = {0, 0, 0, 0};
    DWORD error = ERROR_NOT_READY;

    slot->op = FS_OP_FREE_SPACE;
    if (volume_ask(slot) == VolumeAnswered) {
        error = slot->error;
        memcpy(answers, slot->results, sizeof(answers));
    }
    volume_end(slot);

    if (error == ERROR_SUCCESS && !free_space_sane(answers)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }
    cap_free_space(answers);

    return put_free_space(outs, answers);
}

/*
 * Q56DIR cwd_null and cwd_small: a buffer too small for the directory gets
 * nothing, and the answer is the size it needs, its NUL counted, with error
 * 111.
 */
DWORD WINAPI k32_GetCurrentDirectoryA(DWORD nBufferLength, char *lpBuffer)
{
    const char *directory = process_current_directory();
    DWORD length = (DWORD) strlen(directory);

    if (nBufferLength < length + 1) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return length + 1;
    }
    if (!process_copy_out(lpBuffer, directory, length + 1)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return length;
}

/*
 * Q56DIR cd: on a served drive, any directory, kept as it was spelt, alias
 * and all, its trailing '\\' dropped; one that is not there 2, a file 267.
 * Elsewhere only the root, under any spelling (cd_slash, cd_dot, cd_drive).
 */
BOOL WINAPI k32_SetCurrentDirectoryA(const char *lpPathName)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;
    uint32_t attributes = 0;

    switch (served_name(lpPathName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        error = ask_named(FS_OP_ATTRIBUTES, full, NULL, 0, &attributes);
        if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
            return answered(ERROR_FILE_NOT_FOUND);
        }
        if (error == ERROR_SUCCESS && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
            return answered(ERROR_DIRECTORY);
        }
        if (error == ERROR_SUCCESS) {
            drop_separator(full);
            process_set_current_directory_of(process_current(), full);
        }
        return answered(error);
    case NameUnserved:
    default:
        break;
    }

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
    switch (file_path_full(process_current_directory(), name_copy, full_copy, &part)) {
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

static bool has_wildcard(const char *name)
{
    for (; *name != '\0'; name++) {
        if (*name == '*' || *name == '?') {
            return true;
        }
    }

    return false;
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
    if (volume_exists((uint8_t) path[0]) && has_wildcard(path)) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_FILE_ATTRIBUTES;
    }

    FsSlot *slot = volume_begin((uint8_t) path[0], &result);

    if (slot == NULL) {
        if (result == VolumeNone) {
            return attributes_of(kind);
        }
        thread_set_last_error(ERROR_NOT_READY);
        return INVALID_FILE_ATTRIBUTES;
    }

    slot->op = FS_OP_ATTRIBUTES;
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

/*
 * A served drive's server keeps Q55FILE's rules (setattr). Elsewhere the
 * root's attributes are not a program's to change (PROVISIONAL).
 */
BOOL WINAPI k32_SetFileAttributesA(const char *lpFileName, DWORD dwFileAttributes)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;

    switch (served_name(lpFileName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        return answered(ask_named(FS_OP_SET_ATTRIBUTES, full, NULL, dwFileAttributes, NULL));
    case NameUnserved:
    default:
        break;
    }

    path_kind_t kind = resolve(lpFileName);

    thread_set_last_error(kind == PathRoot ? ERROR_ACCESS_DENIED : missing(kind));

    return FALSE;
}

/*
 * A served drive's server makes it, by Q56DIR's rules (mk). Elsewhere creating
 * is refused (ADR-110), and a parent that is not there is a path not found
 * (Q56DIR mk_noparent).
 */
BOOL WINAPI k32_CreateDirectoryA(const char *lpPathName, void *lpSecurityAttributes)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;

    (void) lpSecurityAttributes;

    switch (served_name(lpPathName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        return answered(ask_named(FS_OP_MAKE_DIRECTORY, full, NULL, 0, NULL));
    case NameUnserved:
    default:
        break;
    }

    path_kind_t kind = resolve(lpPathName);

    if (kind == PathRoot) {
        thread_set_last_error(ERROR_ALREADY_EXISTS);
    } else if (kind == PathInRoot) {
        thread_set_last_error(ERROR_ACCESS_DENIED);
    } else {
        thread_set_last_error(missing(kind));
    }

    return FALSE;
}

/*
 * Q56DIR rm: on a served drive, a directory that is some program's current
 * one is 16 (PROVISIONAL: told apart by its spelling, so an alias of it is
 * not); the server keeps the rest. Elsewhere a directory that is not there
 * is a path not found, and the root is in use.
 */
BOOL WINAPI k32_RemoveDirectoryA(const char *lpPathName)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;

    switch (served_name(lpPathName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        drop_separator(full);
        if (process_any_current_directory(full)) {
            return answered(ERROR_CURRENT_DIRECTORY);
        }
        return answered(ask_named(FS_OP_REMOVE_DIRECTORY, full, NULL, 0, NULL));
    case NameUnserved:
    default:
        break;
    }

    path_kind_t kind = resolve(lpPathName);

    thread_set_last_error(kind == PathRoot     ? ERROR_ACCESS_DENIED
                          : kind == PathInRoot ? ERROR_PATH_NOT_FOUND
                                               : missing(kind));

    return FALSE;
}

/*
 * A served drive's server moves it, by Q56DIR's rules (mv), to a name on the
 * same drive; another drive is ERROR_NOT_SAME_DEVICE (PROVISIONAL: Windows 95
 * copies a file across drives, which nothing here has asked for).
 */
BOOL WINAPI k32_MoveFileA(const char *lpExistingFileName, const char *lpNewFileName)
{
    char full[FILE_PATH_MAX];
    char full2[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;

    switch (served_name(lpExistingFileName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        if (served_name(lpNewFileName, full2, &error) == NameUnserved) {
            return answered(lpNewFileName == NULL ? ERROR_INVALID_PARAMETER
                                                  : ERROR_NOT_SAME_DEVICE);
        }
        if (error != ERROR_SUCCESS) {
            return answered(error);
        }
        if ((full[0] | 0x20) != (full2[0] | 0x20)) {
            return answered(ERROR_NOT_SAME_DEVICE);
        }
        return answered(ask_named(FS_OP_MOVE, full, full2, 0, NULL));
    case NameUnserved:
    default:
        break;
    }

    path_kind_t kind = resolve(lpExistingFileName);

    (void) lpNewFileName;

    thread_set_last_error(kind == PathRoot ? ERROR_ACCESS_DENIED : missing(kind));

    return FALSE;
}

/*
 * A served drive's server deletes it, by Q55FILE's rules (del). Elsewhere
 * there is nothing to delete: a name is not found, and one the program cannot
 * be read from is a bad parameter.
 */
BOOL WINAPI k32_DeleteFileA(const char *lpFileName)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;
    char first;

    switch (served_name(lpFileName, full, &error)) {
    case NameRefused:
        return answered(error);
    case NameServed:
        return answered(ask_named(FS_OP_DELETE, full, NULL, 0, NULL));
    case NameUnserved:
    default:
        break;
    }

    thread_set_last_error(lpFileName != NULL && process_copy_in(&first, lpFileName, 1)
                              ? ERROR_FILE_NOT_FOUND
                              : ERROR_INVALID_PARAMETER);

    return FALSE;
}

/* A FAT stamp as Win32 counts time; one that names no moment is 0 (PROVISIONAL). */
static FILETIME filetime_of(uint16_t date, uint16_t time, uint32_t hundredths)
{
    CalendarDosStamp stamp = {date, time, hundredths};
    CalendarTime moment;
    uint64_t ticks = 0;
    FILETIME filetime = {0, 0};

    /* The zone has no bias, so local time is the system's (time.c, PROVISIONAL). */
    if (calendar_from_dos(&stamp, &moment) && calendar_to_filetime(&moment, &ticks)) {
        filetime.dwLowDateTime = (DWORD) ticks;
        filetime.dwHighDateTime = (DWORD) (ticks >> 32);
    }

    return filetime;
}

/* The entry a search found, as WIN32_FIND_DATAA holds it; false for a block not the program's. */
static bool put_find_data(const FsSlot *slot, void *lpFindFileData)
{
    const FsFindEntry *entry = (const FsFindEntry *) slot->data;
    WIN32_FIND_DATAA data;

    memset(&data, 0, sizeof(data));
    data.dwFileAttributes = entry->attributes;
    data.ftCreationTime =
        filetime_of(entry->created_date, entry->created_time, entry->created_hundredths);
    data.ftLastAccessTime = filetime_of(entry->accessed_date, 0, 0);
    data.ftLastWriteTime = filetime_of(entry->written_date, entry->written_time, 0);
    data.nFileSizeLow = entry->size;
    for (uint32_t i = 0; i + 1 < sizeof(data.cFileName) && entry->name[i] != '\0'; i++) {
        data.cFileName[i] = entry->name[i];
    }
    for (uint32_t i = 0; i + 1 < sizeof(data.cAlternateFileName) && entry->alias[i] != '\0'; i++) {
        data.cAlternateFileName[i] = entry->alias[i];
    }

    return process_copy_out(lpFindFileData, &data, sizeof(data));
}

/* What a served drive's search answered is an entry. */
static bool found_entry(const FsSlot *slot)
{
    return slot->data_length == sizeof(FsFindEntry);
}

/*
 * A served drive's server searches (Q56DIR find, Q69NAME wild); an answer
 * leaves the last error as it was. Elsewhere nothing is ever found: a name is
 * not found, and one the program cannot be read from is a bad parameter.
 */
DWORD WINAPI k32_FindFirstFileA(const char *lpFileName, void *lpFindFileData)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;
    char first;
    volume_result_t result;

    switch (served_name(lpFileName, full, &error)) {
    case NameRefused:
        answered(error);
        return INVALID_HANDLE_VALUE;
    case NameServed:
        break;
    case NameUnserved:
    default:
        thread_set_last_error(lpFileName != NULL && process_copy_in(&first, lpFileName, 1)
                                  ? ERROR_FILE_NOT_FOUND
                                  : ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    FsSlot *slot = volume_begin((uint8_t) full[0], &result);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return INVALID_HANDLE_VALUE;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);
    error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }

    uint32_t search = slot->results[0];
    FileObject *find = error == ERROR_SUCCESS ? file_object_create_search(full[0], search) : NULL;
    uint32_t handle = WIN32_HANDLE_NONE;

    if (error == ERROR_SUCCESS && find == NULL) {
        volume_tell(full[0], FS_OP_FIND_CLOSE, search);
        error = ERROR_NO_MORE_SEARCH_HANDLES;
    }
    if (find != NULL) {
        handle = handle_table_add(process_handles(), Win32HandleFind, find);
        if (handle == WIN32_HANDLE_NONE) {
            file_object_release(find);
            error = ERROR_NO_MORE_SEARCH_HANDLES;
        } else if (!put_find_data(slot, lpFindFileData)) {
            handle_table_close(process_handles(), handle);
            handle = WIN32_HANDLE_NONE;
            error = ERROR_NOACCESS;
        }
    }
    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return INVALID_HANDLE_VALUE;
    }

    return handle;
}

/* A handle that names no search is invalid (Q56DIR close2), and past the last entry 18. */
BOOL WINAPI k32_FindNextFileA(DWORD hFindFile, void *lpFindFileData)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFindFile);
    volume_result_t result;

    if (entry == NULL || entry->type != Win32HandleFind) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }

    const FileObject *find = entry->object;
    FsSlot *slot = volume_begin(find->drive, &result);

    if (slot == NULL) {
        thread_set_last_error(ERROR_NOT_READY);
        return FALSE;
    }
    slot->op = FS_OP_FIND_NEXT;
    slot->arguments[0] = find->open;

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS && !put_find_data(slot, lpFindFileData)) {
        error = ERROR_NOACCESS;
    }
    volume_end(slot);

    return answered(error);
}

BOOL WINAPI k32_FindClose(DWORD hFindFile)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), hFindFile);

    if (entry == NULL || entry->type != Win32HandleFind) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    handle_table_close(process_handles(), hFindFile);

    return TRUE;
}
