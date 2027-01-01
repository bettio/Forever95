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
#include "change.h"
#include "device_names.h"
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
#define DRIVE_CDROM 5U
#define NORMAL_ATTRIBUTES 0x00000080U /* FILE_ATTRIBUTE_NORMAL */

#define ERROR_BUFFER_OVERFLOW 111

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
    /* Empty, or with a character that no path has. */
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

    switch (process_path_full(name_copy, full_copy, &part)) {
    case FilePathEmpty:
    case FilePathBad:
        return PathEmpty;
    case FilePathTooLong:
        return PathRefused;
    case FilePathRemote:
        return PathDeeper;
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

DWORD kernel32_path_error(file_path_error_t made)
{
    switch (made) {
    case FilePathOk:
        return ERROR_SUCCESS;
    case FilePathEmpty:
    case FilePathBad:
        return ERROR_BAD_PATHNAME;
    case FilePathRemote:
        return ERROR_BAD_NETPATH;
    case FilePathTooLong:
    default:
        return ERROR_FILENAME_EXCED_RANGE;
    }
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
 * drive a server offers. An empty name, and one with a character that no path
 * has, is 161 and one too long 206 there, whatever the call (Q55FILE, Q56DIR,
 * Q69NAME, Q138ODD), and one on another computer 53, none being there; a name
 * the program cannot be read from is left to the old rules.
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
        resolved = process_path_full(copy, full, &part);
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
    if (copied == UserAccessOk && (copy[0] == '\0' || resolved == FilePathBad)) {
        *error_out = ERROR_BAD_PATHNAME;
        return NameRefused;
    }
    if (copied == UserAccessTooLong || resolved == FilePathTooLong) {
        *error_out = ERROR_FILENAME_EXCED_RANGE;
        return NameRefused;
    }
    if (resolved == FilePathRemote || file_path_elsewhere(full)) {
        *error_out = ERROR_BAD_NETPATH;
        return NameRefused;
    }

    return NameServed;
}

DWORD kernel32_asked_first(DWORD error)
{
    return error == ERROR_BAD_NETPATH ? ERROR_ACCESS_DENIED : error;
}

/*
 * One request naming entries of a served drive, and its error: the server's,
 * or 21 when it is gone. The answer's first result goes to result_out.
 */
static DWORD ask_named_alone(uint32_t op, const char *full, const char *full2, uint32_t argument,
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

/* What a request that changes a folder tells the watches on it (ADR-224, run 11's Q98WAIT). */
static uint32_t change_kinds(uint32_t op)
{
    switch (op) {
    case FS_OP_MAKE_DIRECTORY:
    case FS_OP_REMOVE_DIRECTORY:
        return CHANGE_DIR_NAME;
    case FS_OP_DELETE:
        return CHANGE_FILE_NAME;
    case FS_OP_MOVE:
        return CHANGE_FILE_NAME | CHANGE_DIR_NAME;
    case FS_OP_SET_ATTRIBUTES:
        return CHANGE_ATTRIBUTES;
    case FS_OP_COPY:
        return CHANGE_FILE_NAME | CHANGE_SIZE | CHANGE_LAST_WRITE;
    default:
        return 0;
    }
}

/*
 * ask_named_alone, and the change it made told to the watches it reaches,
 * placed before it is made. A move is a name gone from one folder and one
 * come to another, so a watch on one folder holds two changes (Q98WAIT mx
 * rename's pre=0x3 at the next delete); a copy is the copy come (PROVISIONAL:
 * which kinds it is, as a file made and written).
 */
static DWORD ask_named(uint32_t op, const char *full, const char *full2, uint32_t argument,
                       uint32_t *result_out)
{
    uint32_t kinds = change_kinds(op);

    if (kinds == 0 || !kernel32_changes_watched()) {
        return ask_named_alone(op, full, full2, argument, result_out);
    }

    ChangePlace from;
    ChangePlace to;

    kernel32_change_place(full, &from);
    to.known = false;
    if (full2 != NULL) {
        kernel32_change_place(full2, &to);
    }

    DWORD error = ask_named_alone(op, full, full2, argument, result_out);

    if (error == ERROR_SUCCESS) {
        if (op != FS_OP_COPY) {
            kernel32_change_signal(&from, kinds);
        }
        if (op == FS_OP_MOVE || op == FS_OP_COPY) {
            kernel32_change_signal(&to, kinds);
        }
    }

    return error;
}

static void cap_free_space(DWORD answers[4]);
static bool free_space_sane(const DWORD answers[4]);

DWORD kernel32_named(uint32_t op, const char *full, const char *full2, uint32_t argument)
{
    return ask_named(op, full, full2, argument, NULL);
}

uint32_t kernel32_cluster_bytes(uint8_t letter)
{
    volume_result_t result;
    FsSlot *slot = volume_exists(letter) ? volume_begin(letter, &result) : NULL;
    DWORD answers[4] = {0, 0, 0, 0};

    if (slot == NULL) {
        return 0;
    }
    slot->op = FS_OP_FREE_SPACE;
    if (volume_ask(slot) == VolumeAnswered && slot->error == ERROR_SUCCESS) {
        memcpy(answers, slot->results, sizeof(answers));
    }
    volume_end(slot);
    if (!free_space_sane(answers)) {
        return 0;
    }
    cap_free_space(answers);

    return answers[0] * answers[1];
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

/* The device a program's name names, and how it was written; DeviceNameNone for a file's. */
static device_name_t device_of(const char *name, device_form_t *form_out,
                               char found_out[DEVICE_NAME_SIZE])
{
    char given[FILE_PATH_MAX];

    if (name == NULL || process_user_string(given, sizeof(given), name) != UserAccessOk) {
        return DeviceNameNone;
    }

    return device_name_of(given, form_out, found_out);
}

/* The error a program's name's characters give before the disk (kernel32_name_error), or 0. */
static DWORD given_name_error(const char *name)
{
    char given[FILE_PATH_MAX];

    if (name == NULL || process_user_string(given, sizeof(given), name) != UserAccessOk) {
        return ERROR_SUCCESS;
    }

    return kernel32_name_error(given);
}

/* A directory's full path without the '\\' a name may end in, unless it is a root. */
static void drop_separator(char *full)
{
    size_t length = strlen(full);

    /* Two are kept: with them it is no directory's (Q138ODD). */
    if (length > 3 && full[length - 1] == '\\' && full[length - 2] != '\\') {
        full[length - 1] = '\0';
    }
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

typedef enum
{
    RootOfDrive,
    RootNotRoot,
    RootEmpty,
    RootUnreadable
} root_kind_t;

/*
 * What a root names to the drive calls (Q56DIR dtype, free, vol): NULL and
 * "\" the current directory's drive, "X:\" with nothing after it drive X; ""
 * names nothing, and any other name, "C:" or a directory below a root, is no
 * root. '/' is not a separator here (PROVISIONAL).
 */
static root_kind_t root_of(const char *name, char *letter_out)
{
    char root[4] = {'\0', '\0', '\0', '\0'};

    *letter_out = process_current_directory()[0];
    if (name == NULL) {
        return RootOfDrive;
    }
    if (!copy_root(name, root)) {
        return RootUnreadable;
    }
    if (root[0] == '\0') {
        return RootEmpty;
    }
    if (root[0] == '\\' && root[1] == '\0') {
        return RootOfDrive;
    }
    if (((root[0] | 0x20) >= 'a' && (root[0] | 0x20) <= 'z') && root[1] == ':' && root[2] == '\\' &&
        root[3] == '\0') {
        *letter_out = (char) (root[0] & ~0x20);
        return RootOfDrive;
    }

    return RootNotRoot;
}

/* C: is always there, served or not (ADR-168); another letter while a server offers it. */
static bool drive_there(char letter)
{
    return letter == 'C' || volume_exists((uint8_t) letter);
}

/* C:, and every other letter a server offers, a CD-ROM drive's with no disc in among them. */
DWORD WINAPI k32_GetLogicalDrives(void)
{
    DWORD drives = DRIVE_C_BIT;

    for (char letter = 'A'; letter <= 'Z'; letter++) {
        if (volume_exists((uint8_t) letter)) {
            drives |= 1U << (letter - 'A');
        }
    }

    return drives;
}

#define DRIVE_LETTER_COUNT 26U
#define DRIVE_STRING_SIZE 4U
#define DRIVE_LIST_MAX_SIZE (DRIVE_LETTER_COUNT * DRIVE_STRING_SIZE + 1U)

/*
 * Fills list with all drive strings, in lower case as Windows 95's (Q107KRN),
 * and the closing NUL, and returns the size with that NUL.
 */
static DWORD build_drive_list(DWORD drives, char list[DRIVE_LIST_MAX_SIZE])
{
    DWORD size = 0U;

    for (DWORD index = 0U; index < DRIVE_LETTER_COUNT; index++) {
        if ((drives & ((DWORD) 1U << index)) != 0U) {
            list[size] = (char) ('a' + (int) index);
            list[size + 1U] = ':';
            list[size + 2U] = '\\';
            list[size + 3U] = '\0';
            size += DRIVE_STRING_SIZE;
        }
    }
    list[size] = '\0';

    return size + 1U;
}

/*
 * A buffer too small for the whole list gets the strings that fit and no end of
 * the list, and the answer is the size to come back with (Q107KRN). One that
 * cannot be written is answered 0 with ERROR_NOACCESS (PROVISIONAL).
 */
DWORD WINAPI k32_GetLogicalDriveStringsA(DWORD nBufferLength, char *lpBuffer)
{
    char list[DRIVE_LIST_MAX_SIZE];
    DWORD list_size = build_drive_list(k32_GetLogicalDrives(), list);

    if (nBufferLength == 0U) {
        return list_size;
    }

    /* The whole buffer has to be writable, even where the list does not reach. */
    if (!process_user_writable(lpBuffer, nBufferLength)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0U;
    }

    DWORD copy_size = list_size;
    DWORD result = list_size - 1U;

    if (nBufferLength < list_size) {
        /* The last byte stays free, so a string that would end on it is left out as well. */
        copy_size = (nBufferLength - 1U) / DRIVE_STRING_SIZE * DRIVE_STRING_SIZE;
        result = list_size;
    }

    /* The memory cannot go away after the check, but every copy's answer is looked at. */
    if (copy_size != 0U && !process_copy_out(lpBuffer, list, copy_size)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0U;
    }

    return result;
}

/* The last error a look for the drive's label leaves: 2 for a volume that has none. */
static DWORD label_error(char letter)
{
    volume_result_t result;
    FsSlot *slot = volume_begin((uint8_t) letter, &result);

    if (slot == NULL) {
        return result == VolumeNone ? ERROR_FILE_NOT_FOUND : ERROR_NOT_READY;
    }
    slot->op = FS_OP_VOLUME;

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && slot->data[0] == '\0') {
        error = ERROR_FILE_NOT_FOUND;
    }
    volume_end(slot);

    return error;
}

/*
 * Q56DIR dtype: a root of a drive there is fixed; any other name has no root
 * and keeps the error (a, z, c_noslash, c_dir), "" with 161. Windows 95 looks
 * for the volume's label on the way, and leaves what that answered: 2 with
 * no label (c, c_lower, null, backslash), nothing with one, and the drive's
 * refusal when the volume is locked or has no file system (Q111LV0, Q111LV4,
 * Q111FMT fixed). A CD-ROM drive's root is one, disc or not, and keeps the
 * error (Q77DRV dtype, the drive empty).
 */
DWORD WINAPI k32_GetDriveTypeA(const char *lpRootPathName)
{
    char letter;

    switch (root_of(lpRootPathName, &letter)) {
    case RootOfDrive:
        if (volume_is_cd_rom((uint8_t) letter)) {
            return DRIVE_CDROM;
        }
        if (drive_there(letter)) {
            DWORD error = label_error(letter);

            if (error != ERROR_SUCCESS) {
                thread_set_last_error(error);
            }
            return DRIVE_FIXED;
        }
        return DRIVE_NO_ROOT_DIR;
    case RootEmpty:
        thread_set_last_error(ERROR_BAD_PATHNAME);
        return DRIVE_NO_ROOT_DIR;
    case RootNotRoot:
    case RootUnreadable:
    default:
        return DRIVE_NO_ROOT_DIR;
    }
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
 * C: with no server holds nothing and has no room (PROVISIONAL: what a
 * program makes of a 0-byte disk is its own business; the geometry is a
 * common one). Any other letter nobody serves is no drive (Q56DIR free z).
 */
static BOOL free_space_unserved(char letter, DWORD *const outs[4])
{
    const DWORD answers[4] = {8, 512, 0, 0};

    if (letter != 'C') {
        thread_set_last_error(ERROR_INVALID_DRIVE);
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
    char letter;
    volume_result_t result;

    switch (root_of(lpRootPathName, &letter)) {
    case RootOfDrive:
        break;
    case RootUnreadable:
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    default:
        thread_set_last_error(ERROR_INVALID_NAME);
        return FALSE;
    }
    if (!volume_exists((uint8_t) letter)) {
        return free_space_unserved(letter, outs);
    }

    FsSlot *slot = volume_begin((uint8_t) letter, &result);

    if (slot == NULL) {
        if (result == VolumeNone) {
            return free_space_unserved(letter, outs);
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

/* Any name from "X:\\" on names drive X, a folder below its root included. */
static root_kind_t drive_of(const char *name, char *letter_out)
{
    char root[4] = {'\0', '\0', '\0', '\0'};
    root_kind_t kind = root_of(name, letter_out);

    if (kind != RootNotRoot || !copy_root(name, root)) {
        return kind;
    }
    if (((root[0] | 0x20) >= 'a' && (root[0] | 0x20) <= 'z') && root[1] == ':' && root[2] == '\\') {
        *letter_out = (char) (root[0] & ~0x20);
        return RootOfDrive;
    }

    return kind;
}

/* A count of bytes as a ULARGE_INTEGER: the low DWORD, then the high. */
static bool put_bytes(void *out, uint64_t bytes)
{
    uint32_t halves[2] = {(uint32_t) bytes, (uint32_t) (bytes >> 32)};

    return out == NULL || process_copy_out(out, halves, sizeof(halves));
}

/*
 * GetDiskFreeSpaceExA, which OSR2 added: the server's geometry in bytes,
 * never capped (SHOTSW6's freeex read 4,184,732 KB in all and 3,742,180 KB
 * free on a C: that GetDiskFreeSpaceA capped at 2,096,832 KB). With no
 * quotas, what the caller may use is all that is free. A root names its
 * drive as for GetDiskFreeSpaceA, and so does any folder below it
 * (PROVISIONAL: only roots were asked).
 */
BOOL WINAPI k32_GetDiskFreeSpaceExA(const char *lpDirectoryName, void *lpFreeBytesAvailableToCaller,
                                    void *lpTotalNumberOfBytes, void *lpTotalNumberOfFreeBytes)
{
    char letter;
    volume_result_t result;
    DWORD answers[4] = {8, 512, 0, 0};
    DWORD error = ERROR_NOT_READY;

    switch (drive_of(lpDirectoryName, &letter)) {
    case RootOfDrive:
        break;
    case RootUnreadable:
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    default:
        thread_set_last_error(ERROR_INVALID_NAME);
        return FALSE;
    }

    FsSlot *slot = volume_exists((uint8_t) letter) ? volume_begin((uint8_t) letter, &result) : NULL;

    if (slot == NULL) {
        if (letter != 'C') {
            thread_set_last_error(ERROR_INVALID_DRIVE);
            return FALSE;
        }
        /* C: with no server holds nothing and has no room, as for GetDiskFreeSpaceA. */
        error = ERROR_SUCCESS;
    } else {
        slot->op = FS_OP_FREE_SPACE;
        if (volume_ask(slot) == VolumeAnswered) {
            error = slot->error;
            memcpy(answers, slot->results, sizeof(answers));
        }
        volume_end(slot);
        if (error == ERROR_SUCCESS && !free_space_sane(answers)) {
            error = ERROR_GEN_FAILURE;
        }
    }
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return FALSE;
    }

    uint32_t cluster_bytes = answers[0] * answers[1];
    uint64_t free_bytes = (uint64_t) answers[2] * cluster_bytes;
    uint64_t total_bytes = (uint64_t) answers[3] * cluster_bytes;

    if (!put_bytes(lpFreeBytesAvailableToCaller, free_bytes) ||
        !put_bytes(lpTotalNumberOfBytes, total_bytes) ||
        !put_bytes(lpTotalNumberOfFreeBytes, free_bytes)) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * GetVolumeInformationA's answers for a FAT volume, unless its server gives
 * its own: long names, case kept, Unicode names.
 */
#define VOLUME_LONGEST_NAME 255U
#define VOLUME_FLAGS 0x00004006U

/* A name into a program's buffer of size bytes, its NUL included; false with the error set. */
static bool put_volume_name(char *buffer, DWORD size, const char *name)
{
    size_t length = strlen(name) + 1;

    if (length > size) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return false;
    }
    if (!process_copy_out(buffer, name, length)) {
        thread_set_last_error(ERROR_NOACCESS);
        return false;
    }

    return true;
}

DWORD kernel32_served_label(char letter, char *out, uint32_t size)
{
    volume_result_t result;
    FsSlot *slot = volume_begin((uint8_t) letter, &result);
    DWORD error = ERROR_NOT_READY;

    out[0] = '\0';
    if (slot == NULL) {
        return result == VolumeNone ? ERROR_INVALID_DATA : ERROR_NOT_READY;
    }
    slot->op = FS_OP_VOLUME;
    if (volume_ask(slot) == VolumeAnswered) {
        error = slot->error;
    }
    if (error == ERROR_SUCCESS) {
        /* A FAT label is eleven characters at most, a disc's 32. */
        uint32_t length = 0;

        while (length < 32U && length + 1U < size && slot->data[length] != '\0') {
            out[length] = (char) slot->data[length];
            length++;
        }
        while (length > 0 && out[length - 1U] == ' ') {
            length--;
        }
        out[length] = '\0';
    }
    volume_end(slot);

    return error;
}

/*
 * Q56DIR vol and volm: a root as GetDriveTypeA takes it, else 161 with
 * nothing written (c_dir, c_noslash); 13 for a letter nobody serves (z). The
 * serial, the longest name and the flags are written first, so a file system
 * buffer too small fails with 111 after them (c_fs2, c_fs4). Asked for the
 * label of a volume that has none, the answer leaves error 2 (c, null,
 * c_name1; kept with no buffers, c_nobufs; PROVISIONAL: the label's lookup
 * missing, read from those four).
 */
BOOL WINAPI k32_GetVolumeInformationA(const char *lpRootPathName, char *lpVolumeNameBuffer,
                                      DWORD nVolumeNameSize, DWORD *lpVolumeSerialNumber,
                                      DWORD *lpMaximumComponentLength, DWORD *lpFileSystemFlags,
                                      char *lpFileSystemNameBuffer, DWORD nFileSystemNameSize)
{
    /* A FAT label is eleven characters at most, a disc's 32. */
    char label[33];
    DWORD longest = VOLUME_LONGEST_NAME;
    DWORD flags = VOLUME_FLAGS;
    char letter;
    volume_result_t result;
    DWORD serial = 0;
    uint32_t fat = 0;

    switch (root_of(lpRootPathName, &letter)) {
    case RootOfDrive:
        break;
    case RootUnreadable:
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    default:
        thread_set_last_error(ERROR_BAD_PATHNAME);
        return FALSE;
    }

    FsSlot *slot = volume_begin((uint8_t) letter, &result);

    if (slot == NULL) {
        thread_set_last_error(result == VolumeNone ? ERROR_INVALID_DATA : ERROR_NOT_READY);
        return FALSE;
    }
    slot->op = FS_OP_VOLUME;

    DWORD error = ERROR_NOT_READY;

    if (volume_ask(slot) == VolumeAnswered) {
        error = slot->error;
        serial = slot->results[0];
        fat = slot->results[1];
        flags = slot->results[2] != 0 ? slot->results[2] : flags;
        longest = slot->results[3] != 0 ? slot->results[3] : longest;
        memcpy(label, slot->data, sizeof(label));
        label[sizeof(label) - 1] = '\0';
    }
    volume_end(slot);
    if (error != ERROR_SUCCESS) {
        /* Q77DRV cdvol: a drive with no medium still writes a serial (0, PROVISIONAL: its value).
         */
        if (error == ERROR_NOT_READY && lpVolumeSerialNumber != NULL) {
            DWORD none = 0;

            (void) process_copy_out(lpVolumeSerialNumber, &none, sizeof(none));
        }
        thread_set_last_error(error);
        return FALSE;
    }

    if ((lpVolumeSerialNumber != NULL &&
         !process_copy_out(lpVolumeSerialNumber, &serial, sizeof(serial))) ||
        (lpMaximumComponentLength != NULL &&
         !process_copy_out(lpMaximumComponentLength, &longest, sizeof(longest))) ||
        (lpFileSystemFlags != NULL &&
         !process_copy_out(lpFileSystemFlags, &flags, sizeof(flags)))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }
    /*
     * Q77DRV name8all: the file system's name is written before the label is
     * found too long for its buffer (PROVISIONAL with both too short).
     */
    if (lpFileSystemNameBuffer != NULL &&
        !put_volume_name(lpFileSystemNameBuffer, nFileSystemNameSize,
                         fat == FS_VOLUME_CDFS ? "CDFS"
                         : fat == 32           ? "FAT32"
                                               : "FAT")) {
        return FALSE;
    }
    if (lpVolumeNameBuffer != NULL &&
        !put_volume_name(lpVolumeNameBuffer, nVolumeNameSize, label)) {
        return FALSE;
    }
    if (lpVolumeNameBuffer != NULL && label[0] == '\0') {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
    }

    return TRUE;
}

/*
 * Q70FIO dir: C:\WINDOWS, 10 characters; a buffer of 10 or fewer gets nothing
 * and the answer is 11, the last error left alone either way.
 */
UINT WINAPI k32_GetWindowsDirectoryA(char *lpBuffer, UINT uSize)
{
    static const char windows[] = K32_WINDOWS_DIRECTORY;

    if (uSize < sizeof(windows)) {
        return sizeof(windows);
    }

    return process_copy_out(lpBuffer, windows, sizeof(windows)) ? sizeof(windows) - 1 : 0;
}

/*
 * Q70FIO dir: C:\WINDOWS\SYSTEM, 17 characters; a buffer of 17 or fewer gets
 * nothing and the answer is 18, the last error left alone either way.
 */
UINT WINAPI k32_GetSystemDirectoryA(char *lpBuffer, UINT uSize)
{
    static const char directory[] = K32_SYSTEM_DIRECTORY;

    if (uSize < sizeof(directory)) {
        return sizeof(directory);
    }

    return process_copy_out(lpBuffer, directory, sizeof(directory)) ? sizeof(directory) - 1 : 0;
}

/* What GetTempFileNameA makes its file with. */
#define TEMP_ACCESS 0x40000000U /* GENERIC_WRITE */
#define TEMP_DISPOSITION 1U     /* CREATE_NEW */
#define TEMP_ATTRIBUTES NORMAL_ATTRIBUTES
#define ERROR_FILE_EXISTS 80U
/* "\", three characters of prefix, four hexadecimal digits and ".TMP". */
#define TEMP_NAME_MAX 12U
#define TEMP_PREFIX_MAX 3U

/*
 * The number GetTempFileNameA tries first when given none: the last one it
 * gave, so that a number is taken again once its file is gone. Q70FIO tfm's
 * own and dot_own answered one number, the first's file deleted between;
 * Q75FIO2 tn answered a number, the next while the first's file was kept,
 * and that next again once both were gone (step 1; 10 in the rehearsal,
 * PROVISIONAL). The boot's first is the tick count (PROVISIONAL: Windows
 * 95's numbers carry a high word of their own, 75:208).
 */
static uint32_t temp_number;

/* @p value's low sixteen bits in capital hexadecimal, without padding. */
static uint32_t temp_digits(char *out, uint32_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    char reversed[4];
    uint32_t count = 0;

    value &= 0xFFFFU;
    do {
        reversed[count++] = digits[value & 0xFU];
        value >>= 4;
    } while (value != 0);
    for (uint32_t i = 0; i < count; i++) {
        out[i] = reversed[count - 1 - i];
    }

    return count;
}

/* The directory, the prefix and the number's digits, and ".TMP". */
static void temp_name(char *out, const char *directory, const char *prefix, uint32_t number)
{
    size_t length = strlen(directory);

    memcpy(out, directory, length);
    if (out[length - 1] != '\\') {
        out[length++] = '\\';
    }
    for (const char *c = prefix; *c != '\0'; c++) {
        out[length++] = *c;
    }
    length += temp_digits(out + length, number);
    memcpy(out + length, ".TMP", sizeof(".TMP"));
}

/*
 * Q70FIO tf: the path resolved against the current directory, up to three
 * characters of the prefix as given, the number's low sixteen bits in capital
 * hexadecimal without padding, and ".TMP". The resolved path is in the buffer
 * before its directory is looked for, so a missing one leaves it there with
 * 0 and error 3 (nodir), whether a number was given or not; one that no
 * directory can have is 161 before that (Q138ODD). A number given
 * makes no file, leaves the last error alone and is the answer; with none,
 * the file is made, the next number tried while a name is taken, and the
 * answer is the number used, with error 0 from the file's close.
 */
UINT WINAPI k32_GetTempFileNameA(const char *lpPathName, const char *lpPrefixString, UINT uUnique,
                                 char *lpTempFileName)
{
    char given[FILE_PATH_MAX];
    char directory[FILE_PATH_MAX];
    char name[FILE_PATH_MAX + TEMP_NAME_MAX];
    char prefix[TEMP_PREFIX_MAX + 1];
    uint32_t length = 0;
    uint32_t attributes = 0;
    int32_t part;

    if (lpPathName == NULL ||
        process_user_string(given, sizeof(given), lpPathName) != UserAccessOk) {
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return 0;
    }

    file_path_error_t made = process_path_full(given, directory, &part);

    if (made != FilePathOk && made != FilePathRemote) {
        thread_set_last_error(made == FilePathBad ? ERROR_BAD_PATHNAME : ERROR_PATH_NOT_FOUND);
        return 0;
    }
    while (lpPrefixString != NULL && length < TEMP_PREFIX_MAX &&
           process_copy_in(&prefix[length], lpPrefixString + length, 1) && prefix[length] != '\0') {
        length++;
    }
    prefix[length] = '\0';

    if (!process_copy_out(lpTempFileName, directory, (uint32_t) strlen(directory) + 1)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }
    if (!volume_exists((uint8_t) directory[0]) || file_path_elsewhere(directory) ||
        kernel32_served_attributes(directory, &attributes) != ERROR_SUCCESS ||
        (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return 0;
    }

    if (uUnique != 0) {
        temp_name(name, directory, prefix, uUnique);
        if (!process_copy_out(lpTempFileName, name, (uint32_t) strlen(name) + 1)) {
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }
        return uUnique;
    }

    if (temp_number == 0) {
        temp_number = k32_GetTickCount();
    }
    for (uint32_t tried = 0, number = temp_number; tried <= 0xFFFFU; tried++, number++) {
        /* A low word of 0 would be a number never given (PROVISIONAL). */
        if ((number & 0xFFFFU) == 0) {
            continue;
        }
        temp_name(name, directory, prefix, number);
        if (!process_copy_out(lpTempFileName, name, (uint32_t) strlen(name) + 1)) {
            thread_set_last_error(ERROR_NOACCESS);
            return 0;
        }

        DWORD file = k32_CreateFileA(lpTempFileName, TEMP_ACCESS, 0, NULL, TEMP_DISPOSITION,
                                     TEMP_ATTRIBUTES, 0);

        if (file != INVALID_HANDLE_VALUE) {
            k32_CloseHandle(file);
            temp_number = number;
            return number;
        }
        if (thread_last_error() != ERROR_FILE_EXISTS) {
            return 0;
        }
    }

    return 0;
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

/* A served drive's folder made current, by SetCurrentDirectoryA's rules below. */
static DWORD change_served(char full[FILE_PATH_MAX])
{
    uint32_t attributes = 0;
    size_t length = strlen(full);
    DWORD error = ask_named(FS_OP_ATTRIBUTES, full, NULL, 0, &attributes);

    if (length > 3 && full[length - 1] == '\\' && full[length - 2] == '\\') {
        return ERROR_PATH_NOT_FOUND;
    }
    if (error == ERROR_FILE_NOT_FOUND || error == ERROR_PATH_NOT_FOUND) {
        return ERROR_FILE_NOT_FOUND;
    }
    if (error == ERROR_SUCCESS && (attributes & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        return ERROR_DIRECTORY;
    }
    if (error == ERROR_SUCCESS) {
        drop_separator(full);
        process_set_current_directory_of(process_current(), full);
    }

    return error;
}

/*
 * DlgDirListA's change of folder (Q93WRAR path, bare, nodir: 2). A drive no
 * server serves keeps its root as the current folder, as SetCurrentDirectoryA
 * finds it (PROVISIONAL: its other names).
 */
DWORD kernel32_change_directory(const char *name)
{
    char full[FILE_PATH_MAX];
    int32_t part;

    if (process_path_full(name, full, &part) != FilePathOk) {
        return ERROR_FILENAME_EXCED_RANGE;
    }
    if (!volume_exists((uint8_t) full[0])) {
        return full[3] == '\0' ? ERROR_SUCCESS : ERROR_FILE_NOT_FOUND;
    }

    return change_served(full);
}

bool kernel32_is_folder(const char *name)
{
    char full[FILE_PATH_MAX];
    int32_t part;
    uint32_t attributes = 0;

    return process_path_full(name, full, &part) == FilePathOk && volume_exists((uint8_t) full[0]) &&
           ask_named(FS_OP_ATTRIBUTES, full, NULL, 0, &attributes) == ERROR_SUCCESS &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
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

    switch (served_name(lpPathName, full, &error)) {
    case NameRefused:
        return answered(kernel32_asked_first(error));
    case NameServed:
        return answered(change_served(full));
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
 * Q69NAME gfl: a name too long is 206, but the path it makes may pass 259 (a
 * relative name of 255 in a directory of 15 makes 271). PROVISIONAL: a name
 * is too long at 260 characters, where the other calls stop; Windows 95 took
 * one of 255 and refused one of 284.
 */
DWORD WINAPI k32_GetFullPathNameA(const char *lpFileName, DWORD nBufferLength, char *lpBuffer,
                                  char **lpFilePart)
{
    char full[2 * FILE_PATH_MAX];
    int32_t part;
    DWORD length;
    user_access_result_t copied =
        lpFileName != NULL ? process_user_string(name_copy, sizeof(name_copy), lpFileName)
                           : UserAccessFault;

    if (copied == UserAccessTooLong) {
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    }
    if (copied != UserAccessOk) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return 0;
    }
    switch (process_path_full_sized(name_copy, full, sizeof(full), &part)) {
    case FilePathEmpty:
    case FilePathBad:
        thread_set_last_error(ERROR_BAD_PATHNAME);
        return 0;
    case FilePathTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return 0;
    case FilePathOk:
    case FilePathRemote:
    default:
        break;
    }

    length = (DWORD) strlen(full);
    /*
     * Q70FIO c_bare and Q72FLOP's "D:": a drive named alone is its
     * directory with the '\' after it, and no file part. Only this call is
     * known to say so; the others read "X:" as that directory itself
     * (PROVISIONAL: FindFirstFileA of a drive alone is unmeasured).
     */
    if (name_copy[0] != '\0' && name_copy[1] == ':' && name_copy[2] == '\0' &&
        full[length - 1] != '\\') {
        full[length++] = '\\';
        full[length] = '\0';
        part = -1;
    }
    if (nBufferLength < length + 1) {
        thread_set_last_error(ERROR_BUFFER_OVERFLOW);
        return length + 1;
    }
    if (!process_copy_out(lpBuffer, full, length + 1)) {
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
    device_form_t form;
    char device_text[DEVICE_NAME_SIZE];
    device_name_t device = device_of(lpFileName, &form, device_text);

    /* Q69NAME dv: a device has no attributes, on any drive. */
    if (device != DeviceNameNone) {
        thread_set_last_error(device_name_answers(device, form, false).attributes_error);
        return INVALID_FILE_ATTRIBUTES;
    }

    char path[FILE_PATH_MAX];
    DWORD refused = ERROR_SUCCESS;

    /* Q77DRV lat: on a served drive, a full path of 260 or more is 206, as CreateFileA's is. */
    if (served_name(lpFileName, path, &refused) == NameRefused) {
        thread_set_last_error(kernel32_asked_first(refused));
        return INVALID_FILE_ATTRIBUTES;
    }

    path_kind_t kind = resolve(lpFileName);
    volume_result_t result;

    if (kind == PathRefused || kind == PathEmpty) {
        return attributes_of(kind);
    }
    /* Q69NAME dv COM5 colon: a name with ':' past its drive's is not found. */
    if (given_name_error(lpFileName) == ERROR_FILE_NOT_FOUND) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_FILE_ATTRIBUTES;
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
        return answered(kernel32_asked_first(error));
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

/* The length of a name served_name took, as the program gave it. */
static size_t given_length(const char *name)
{
    char given[FILE_PATH_MAX];

    return process_user_string(given, sizeof(given), name) == UserAccessOk ? strlen(given) : 0;
}

/*
 * Q69NAME md: a directory's name of 247 characters or more is too long, as a
 * directory must leave room for an 8.3 name in a path; a relative name is
 * held to its own length (rel_mk). PROVISIONAL: why 247.
 */
#define DIRECTORY_NAME_MAX 246U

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
        return answered(kernel32_asked_first(error));
    case NameServed:
        if (given_length(lpPathName) > DIRECTORY_NAME_MAX) {
            return answered(ERROR_FILENAME_EXCED_RANGE);
        }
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
 * Q77DRV xdrive: a move to another drive is a copy made anew, 5 where a name
 * is there already (mv_onto), then the source's delete. A delete refused is
 * tried once more with the source's attributes cleared, and the move answers
 * TRUE whatever that second delete does, keeping the first refusal's error:
 * a read-only source goes (mv_ro), an open one stays with its attributes
 * cleared (mv_open). A directory is no file to copy (mv_dir, 5). The copy
 * asks the source's attributes first, as CopyFileA does (Q88DRV2 mv_from).
 */
static BOOL move_across(const char *from, const char *to)
{
    DWORD error = kernel32_served_attributes(from, NULL);

    if (error != ERROR_SUCCESS) {
        return answered(error);
    }
    error = kernel32_file_copy_across(from, to, FS_COPY_REFUSES);

    if (error != ERROR_SUCCESS) {
        return answered(error == ERROR_FILE_EXISTS ? ERROR_ACCESS_DENIED : error);
    }
    error = ask_named(FS_OP_DELETE, from, NULL, 0, NULL);
    if (error != ERROR_SUCCESS) {
        (void) ask_named(FS_OP_SET_ATTRIBUTES, from, NULL, NORMAL_ATTRIBUTES, NULL);
        (void) ask_named(FS_OP_DELETE, from, NULL, 0, NULL);
    }
    thread_set_last_error(error);

    return TRUE;
}

/*
 * A served drive's server moves it, by Q56DIR's rules (mv), to a name on the
 * same drive; another drive's name takes a copy and a delete (move_across).
 * A name no server serves is not the same device (PROVISIONAL).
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
        /* Q69NAME forbidden: a new name is held to a made file's characters. */
        error = given_name_error(lpNewFileName);
        if (error != ERROR_SUCCESS) {
            return answered(error);
        }
        if ((full[0] | 0x20) != (full2[0] | 0x20)) {
            return move_across(full, full2);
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
 * Windows 95's MoveFileExA is not implemented, as Win32 documents: it answers
 * ERROR_CALL_NOT_IMPLEMENTED before looking at a file, so replacing, copying,
 * the delay until reboot and the write-through all fail, and installers fall
 * back on WININIT.INI. A name that cannot be read answers as other unreadable
 * arguments do here (PROVISIONAL).
 */
BOOL WINAPI k32_MoveFileExA(const char *lpExistingFileName, const char *lpNewFileName,
                            DWORD dwFlags)
{
    char first;

    (void) dwFlags;

    if ((lpExistingFileName != NULL && !process_copy_in(&first, lpExistingFileName, 1)) ||
        (lpNewFileName != NULL && !process_copy_in(&first, lpNewFileName, 1))) {
        return answered(ERROR_NOACCESS);
    }

    return answered(ERROR_CALL_NOT_IMPLEMENTED);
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
        return answered(kernel32_asked_first(error));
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

/*
 * What FindFirstFileA and FindNextFileA do with a program's block before they
 * look for anything (Q121FFD): one that it cannot write to the last byte is a
 * bad parameter, and the two reserved words are 0 from then on, whatever comes
 * of the call.
 */
static bool begin_find_data(void *lpFindFileData)
{
    static const DWORD reserved[2];
    uint8_t *block = lpFindFileData;

    return process_user_writable(block, sizeof(WIN32_FIND_DATAA)) &&
           process_copy_out(&block[offsetof(WIN32_FIND_DATAA, dwReserved0)], reserved,
                            sizeof(reserved));
}

/*
 * The block's head and each name as far as its end, as Windows 95 writes them:
 * what lies past a name is the program's still (Q121FFD). A setup kit keeps a
 * path there while it asks for each folder's long name.
 */
static bool copy_find_data(const WIN32_FIND_DATAA *data, void *lpFindFileData)
{
    uint8_t *block = lpFindFileData;

    return process_copy_out(block, data, offsetof(WIN32_FIND_DATAA, cFileName)) &&
           process_copy_out(&block[offsetof(WIN32_FIND_DATAA, cFileName)], data->cFileName,
                            strlen(data->cFileName) + 1) &&
           process_copy_out(&block[offsetof(WIN32_FIND_DATAA, cAlternateFileName)],
                            data->cAlternateFileName, strlen(data->cAlternateFileName) + 1);
}

/* The entry a search found, as WIN32_FIND_DATAA holds it; false for a block not the program's. */
static bool put_find_data(const FsFindEntry *entry, void *lpFindFileData)
{
    WIN32_FIND_DATAA data;

    memset(&data, 0, sizeof(data));
    data.dwFileAttributes = entry->attributes;
    data.ftCreationTime =
        kernel32_filetime_of(entry->created_date, entry->created_time, entry->created_hundredths);
    data.ftLastAccessTime = kernel32_filetime_of(entry->accessed_date, 0, 0);
    data.ftLastWriteTime = kernel32_filetime_of(entry->written_date, entry->written_time, 0);
    data.nFileSizeLow = entry->size;
    for (uint32_t i = 0; i + 1 < sizeof(data.cFileName) && entry->name[i] != '\0'; i++) {
        data.cFileName[i] = entry->name[i];
    }
    for (uint32_t i = 0; i + 1 < sizeof(data.cAlternateFileName) && entry->alias[i] != '\0'; i++) {
        data.cAlternateFileName[i] = entry->alias[i];
    }

    return copy_find_data(&data, lpFindFileData);
}

/* What a served drive's search answered is an entry. */
static bool found_entry(const FsSlot *slot)
{
    return slot->data_length == sizeof(FsFindEntry);
}

/*
 * Q69NAME dv and dvn: a search for a device's name finds the device alone, by
 * its name in capitals, with the attribute 0x40 and no size (its size field
 * read as garbage on Windows 95), on any drive; a form no search finds fails
 * with the device's error.
 */
static DWORD find_device(device_name_t device, device_form_t form, const char *text,
                         void *lpFindFileData)
{
    DeviceAnswers answers = device_name_answers(device, form, false);
    WIN32_FIND_DATAA data;

    if (!answers.found) {
        thread_set_last_error(answers.find_error);
        return INVALID_HANDLE_VALUE;
    }
    memset(&data, 0, sizeof(data));
    data.dwFileAttributes = FILE_ATTRIBUTE_DEVICE;
    memcpy(data.cFileName, text, strlen(text) + 1);

    FileObject *find = file_object_create_device(device, false, false);

    if (find == NULL) {
        thread_set_last_error(ERROR_NO_MORE_SEARCH_HANDLES);
        return INVALID_HANDLE_VALUE;
    }
    find->search = true;

    uint32_t handle = handle_table_add(process_handles(), Win32HandleFind, find);

    if (handle == WIN32_HANDLE_NONE) {
        file_object_release(find);
        thread_set_last_error(ERROR_NO_MORE_SEARCH_HANDLES);
        return INVALID_HANDLE_VALUE;
    }
    if (!copy_find_data(&data, lpFindFileData)) {
        handle_table_close(process_handles(), handle);
        thread_set_last_error(ERROR_NOACCESS);
        return INVALID_HANDLE_VALUE;
    }

    return handle;
}

DWORD kernel32_search_first(const char *full, FsFindEntry *entry_out, DWORD *handle_out)
{
    volume_result_t result;
    uint32_t epoch = volume_epoch((uint8_t) full[0]);
    FsSlot *slot = volume_begin((uint8_t) full[0], &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS) {
        uint32_t search = slot->results[0];
        FileObject *find = file_object_create_search(full[0], search, epoch);

        if (find == NULL) {
            volume_tell(full[0], FS_OP_FIND_CLOSE, search);
            error = ERROR_NO_MORE_SEARCH_HANDLES;
        } else {
            *handle_out = handle_table_add(process_handles(), Win32HandleFind, find);
            if (*handle_out == WIN32_HANDLE_NONE) {
                file_object_release(find);
                error = ERROR_NO_MORE_SEARCH_HANDLES;
            }
        }
    }
    if (error == ERROR_SUCCESS) {
        memcpy(entry_out, slot->data, sizeof(*entry_out));
    }
    volume_end(slot);

    return error;
}

/*
 * A served drive's server searches (Q56DIR find, Q69NAME wild); an answer
 * leaves the last error as it was. Elsewhere nothing is ever found. A name that
 * the program cannot read to its end is a bad parameter, as its block is.
 */
DWORD WINAPI k32_FindFirstFileA(const char *lpFileName, void *lpFindFileData)
{
    char full[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;
    device_form_t form;
    char device_text[DEVICE_NAME_SIZE];

    if (lpFileName == NULL || !process_user_string_readable(lpFileName, FILE_PATH_MAX) ||
        !begin_find_data(lpFindFileData)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }

    device_name_t device = device_of(lpFileName, &form, device_text);

    if (device != DeviceNameNone) {
        return find_device(device, form, device_text, lpFindFileData);
    }

    switch (served_name(lpFileName, full, &error)) {
    case NameRefused:
        answered(error);
        return INVALID_HANDLE_VALUE;
    case NameServed:
        break;
    case NameUnserved:
    default:
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }

    FsFindEntry entry;
    DWORD handle = WIN32_HANDLE_NONE;

    error = kernel32_search_first(full, &entry, &handle);
    if (error == ERROR_SUCCESS && !put_find_data(&entry, lpFindFileData)) {
        handle_table_close(process_handles(), handle);
        error = ERROR_NOACCESS;
    }
    if (error != ERROR_SUCCESS) {
        thread_set_last_error(error);
        return INVALID_HANDLE_VALUE;
    }

    return handle;
}

/*
 * Q56DIR copy: both names on one served drive, the copy made by its server,
 * and a success leaves the last error at 0 (copy_new, copy_over, copy_ro);
 * Q77DRV xdrive: names on two drives, the copy made by both servers
 * (kernel32_file_copy_across), by the same rules. A file on no served drive
 * is not found, nor a copy's directory there (PROVISIONAL). The source's
 * attributes are asked first: a source on a drive with no disc answers 5,
 * as the attributes of a name there do, where its open answers 21 (Q88DRV2
 * cp_from, cp_within).
 */
BOOL WINAPI k32_CopyFileA(const char *lpExistingFileName, const char *lpNewFileName,
                          BOOL bFailIfExists)
{
    char from[FILE_PATH_MAX];
    char to[FILE_PATH_MAX];
    DWORD error = ERROR_SUCCESS;
    uint32_t how = bFailIfExists != FALSE ? FS_COPY_REFUSES : FS_COPY_REPLACES;

    switch (served_name(lpExistingFileName, from, &error)) {
    case NameRefused:
        return answered(kernel32_asked_first(error));
    case NameUnserved:
        return answered(ERROR_FILE_NOT_FOUND);
    case NameServed:
    default:
        break;
    }
    switch (served_name(lpNewFileName, to, &error)) {
    case NameRefused:
        return answered(error);
    case NameUnserved:
        return answered(ERROR_PATH_NOT_FOUND);
    case NameServed:
    default:
        break;
    }
    error = kernel32_served_attributes(from, NULL);
    if (error != ERROR_SUCCESS) {
        return answered(error);
    }
    if ((from[0] | 0x20) != (to[0] | 0x20)) {
        error = kernel32_file_copy_across(from, to, how);
    } else {
        error = ask_named(FS_OP_COPY, from, to, how, NULL);
    }
    if (error != ERROR_SUCCESS) {
        return answered(error);
    }
    thread_set_last_error(ERROR_SUCCESS);

    return TRUE;
}

/* At most size - 1 bytes of an entry's name, and its end. */
static void copy_entry_name(char *out, uint32_t size, const char *name)
{
    size_t length = 0;

    while (length + 1 < size && name[length] != '\0') {
        length++;
    }
    memcpy(out, name, length);
    out[length] = '\0';
}

/*
 * The names of the entry a full path names, from one search for that name
 * alone: its long name, which @p long_out may leave out with NULL, and its
 * short one, its alias or its name when that is its only one.
 */
static DWORD entry_names_of(const char *full, char *long_out, uint32_t long_size, char *short_out,
                            uint32_t short_size)
{
    volume_result_t result;
    FsSlot *slot = volume_begin((uint8_t) full[0], &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS) {
        const FsFindEntry *entry = (const FsFindEntry *) slot->data;

        if (long_out != NULL) {
            copy_entry_name(long_out, long_size, entry->name);
        }
        copy_entry_name(short_out, short_size,
                        entry->alias[0] != '\0' ? entry->alias : entry->name);
        volume_tell((uint8_t) full[0], FS_OP_FIND_CLOSE, slot->results[0]);
    }
    volume_end(slot);

    return error;
}

DWORD kernel32_entry_of(const char *full, FsFindEntry *entry_out)
{
    volume_result_t result;
    FsSlot *slot = volume_begin((uint8_t) full[0], &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS) {
        memcpy(entry_out, slot->data, sizeof(*entry_out));
        volume_tell((uint8_t) full[0], FS_OP_FIND_CLOSE, slot->results[0]);
    }
    volume_end(slot);

    return error;
}

uint32_t kernel32_volume_serial(uint8_t letter)
{
    volume_result_t result;
    FsSlot *slot = volume_begin(letter, &result);
    uint32_t serial = 0;

    if (slot == NULL) {
        return 0;
    }
    slot->op = FS_OP_VOLUME;
    if (volume_ask(slot) == VolumeAnswered && slot->error == ERROR_SUCCESS) {
        serial = slot->results[0];
    }
    volume_end(slot);

    return serial;
}

DWORD kernel32_list_entries(const char *full, Kernel32ListEntry *entries, uint32_t capacity,
                            uint32_t *count_out)
{
    volume_result_t result;
    uint8_t letter = (uint8_t) full[0];

    *count_out = 0;
    if (!volume_exists(letter)) {
        return ERROR_SUCCESS;
    }

    FsSlot *slot = volume_begin(letter, &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, full + 2, strlen(full + 2) + 1);

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
    uint32_t search = slot->results[0];

    while (error == ERROR_SUCCESS && found_entry(slot)) {
        const FsFindEntry *entry = (const FsFindEntry *) slot->data;

        if (*count_out < capacity) {
            copy_entry_name(entries[*count_out].name, sizeof(entries[*count_out].name),
                            entry->alias[0] != '\0' ? entry->alias : entry->name);
            entries[*count_out].attributes = (uint8_t) entry->attributes;
            (*count_out)++;
        }
        volume_end(slot);
        slot = volume_begin(letter, &result);
        if (slot == NULL) {
            return ERROR_NOT_READY;
        }
        slot->op = FS_OP_FIND_NEXT;
        slot->arguments[0] = search;
        error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
    }
    volume_end(slot);
    if (*count_out != 0 || error == ERROR_NO_MORE_FILES) {
        volume_tell(letter, FS_OP_FIND_CLOSE, search);
    }

    return error == ERROR_NO_MORE_FILES || error == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : error;
}

/*
 * A search of a pattern on a served drive, each entry handed to @p take until
 * it answers false; the search closed whichever way it ends. ERROR_SUCCESS
 * when nothing matched, as at the end of what did.
 */
static DWORD each_entry(const char *pattern, bool (*take)(const FsFindEntry *entry, void *context),
                        void *context)
{
    volume_result_t result;
    uint8_t letter = (uint8_t) pattern[0];
    size_t length = strlen(pattern);

    if (!volume_exists(letter)) {
        return ERROR_SUCCESS;
    }
    if (length < 3 || length - 2 >= FS_NAME_SIZE) {
        return ERROR_PATH_NOT_FOUND;
    }

    FsSlot *slot = volume_begin(letter, &result);

    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_FIRST;
    memcpy(slot->name, pattern + 2, length - 1);

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
    uint32_t search = slot->results[0];
    bool open = error == ERROR_SUCCESS;

    while (error == ERROR_SUCCESS && found_entry(slot)) {
        FsFindEntry entry;

        memcpy(&entry, slot->data, sizeof(entry));
        volume_end(slot);
        slot = NULL;
        if (!take(&entry, context)) {
            break;
        }
        slot = volume_begin(letter, &result);
        if (slot == NULL) {
            error = ERROR_NOT_READY;
            break;
        }
        slot->op = FS_OP_FIND_NEXT;
        slot->arguments[0] = search;
        error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;
    }
    if (slot != NULL) {
        volume_end(slot);
    }
    if (open) {
        volume_tell(letter, FS_OP_FIND_CLOSE, search);
    }

    return error == ERROR_NO_MORE_FILES || error == ERROR_FILE_NOT_FOUND ? ERROR_SUCCESS : error;
}

static bool is_listed_folder(const FsFindEntry *entry)
{
    return (entry->attributes & FILE_ATTRIBUTE_DIRECTORY) != 0 &&
           (entry->attributes & FILE_ATTRIBUTE_HIDDEN) == 0 && strcmp(entry->name, ".") != 0 &&
           strcmp(entry->name, "..") != 0;
}

typedef struct
{
    Kernel32Folder *folders;
    uint32_t capacity;
    char *names;
    uint32_t names_size;
    uint32_t used;
    uint32_t count;
} FolderList;

static bool take_folder(const FsFindEntry *entry, void *context)
{
    FolderList *list = context;
    size_t length = strlen(entry->name);

    if (!is_listed_folder(entry)) {
        return true;
    }
    if (list->count == list->capacity || list->used + length + 1 > list->names_size) {
        return false;
    }

    Kernel32Folder *folder = &list->folders[list->count];

    memset(folder, 0, sizeof(*folder));
    folder->name_offset = (uint16_t) list->used;
    folder->name_length = (uint16_t) length;
    copy_entry_name(folder->alias, sizeof(folder->alias), entry->alias);
    folder->written_date = entry->written_date;
    folder->written_time = entry->written_time;
    folder->attributes = entry->attributes;
    memcpy(list->names + list->used, entry->name, length + 1);
    list->used += (uint32_t) length + 1U;
    list->count++;

    return true;
}

/* Stops at the first folder found. */
static bool find_folder(const FsFindEntry *entry, void *context)
{
    bool *found = context;

    *found = is_listed_folder(entry);

    return !*found;
}

/* "C:\" for a root, the path and a backslash for any other, then @p name. */
static bool join_pattern(const char *full, const char *name, char *out, size_t size)
{
    size_t length = strlen(full);
    size_t name_length = strlen(name);
    bool root = length == 3;

    if (length + (root ? 0U : 1U) + name_length + 1 > size) {
        return false;
    }
    memcpy(out, full, length);
    if (!root) {
        out[length++] = '\\';
    }
    memcpy(out + length, name, name_length + 1);

    return true;
}

bool kernel32_has_folders(const char *full)
{
    char pattern[FILE_PATH_MAX];
    bool found = false;

    return join_pattern(full, "*.*", pattern, sizeof(pattern)) &&
           each_entry(pattern, find_folder, &found) == ERROR_SUCCESS && found;
}

DWORD kernel32_list_folders(const char *full, Kernel32Folder *folders, uint32_t capacity,
                            char *names, uint32_t names_size, uint32_t *names_used,
                            uint32_t *count_out)
{
    FolderList list = {folders, capacity, names, names_size, *names_used, 0};
    char pattern[FILE_PATH_MAX];

    *count_out = 0;
    if (!join_pattern(full, "*.*", pattern, sizeof(pattern))) {
        return ERROR_PATH_NOT_FOUND;
    }

    DWORD error = each_entry(pattern, take_folder, &list);

    if (error != ERROR_SUCCESS) {
        return error;
    }
    for (uint32_t index = 0; index < list.count; index++) {
        char folder[FILE_PATH_MAX];

        folders[index].has_folders =
            join_pattern(full, names + folders[index].name_offset, folder, sizeof(folder)) &&
            kernel32_has_folders(folder);
    }
    *count_out = list.count;
    *names_used = list.used;

    return ERROR_SUCCESS;
}

static DWORD short_name_of(const char *full, char *out, uint32_t size)
{
    return entry_names_of(full, NULL, 0, out, size);
}

/* A name appended to a path being built, false when it would not fit. */
static bool put_name(char *out, uint32_t *length, const char *name, size_t name_length)
{
    if (*length + name_length >= FILE_PATH_MAX) {
        return false;
    }
    memcpy(out + *length, name, name_length);
    *length += (uint32_t) name_length;
    out[*length] = '\0';

    return true;
}

static void to_upper(char *text)
{
    for (; *text != '\0'; text++) {
        *text = *text >= 'a' && *text <= 'z' ? (char) (*text - 'a' + 'A') : *text;
    }
}

DWORD kernel32_path_forms(const char *full, char *long_out, char *short_out)
{
    char prefix[FILE_PATH_MAX];
    char long_name[FS_NAME_SIZE];
    char short_name[FS_ALIAS_SIZE];
    uint32_t long_length = 0;
    uint32_t short_length = 0;
    uint32_t at = 3;

    if (strlen(full) < 3 || full[1] != ':' || full[2] != '\\') {
        return ERROR_PATH_NOT_FOUND;
    }
    put_name(long_out, &long_length, full, 3);
    put_name(short_out, &short_length, full, 3);
    while (full[at] != '\0') {
        uint32_t start = at;

        while (full[at] != '\0' && full[at] != '\\') {
            at++;
        }
        memcpy(prefix, full, at);
        prefix[at] = '\0';

        DWORD error =
            entry_names_of(prefix, long_name, sizeof(long_name), short_name, sizeof(short_name));

        if (error != ERROR_SUCCESS) {
            return error;
        }
        if (start > 3 && (!put_name(long_out, &long_length, "\\", 1) ||
                          !put_name(short_out, &short_length, "\\", 1))) {
            return ERROR_FILENAME_EXCED_RANGE;
        }
        if (!put_name(long_out, &long_length, long_name, strlen(long_name)) ||
            !put_name(short_out, &short_length, short_name, strlen(short_name))) {
            return ERROR_FILENAME_EXCED_RANGE;
        }
        if (full[at] == '\\') {
            at++;
        }
    }
    to_upper(long_out);
    to_upper(short_out);

    return ERROR_SUCCESS;
}

/*
 * Q56DIR short: each name of the path as it was given becomes its entry's
 * short name, and the rest stays as given: a drive, a leading '\', a relative
 * path, a trailing '\' (long_rel, dir_slash, root). A name that is not there
 * is 3 (missing; PROVISIONAL for a missing directory); a buffer too small gets
 * nothing, and the answer is the size it needs, its NUL counted (small). "."
 * and ".." are kept as they are (PROVISIONAL).
 */
DWORD WINAPI k32_GetShortPathNameA(const char *lpszLongPath, char *lpszShortPath, DWORD cchBuffer)
{
    char given[FILE_PATH_MAX];
    char look[FILE_PATH_MAX];
    char next[FILE_PATH_MAX];
    char out[FILE_PATH_MAX];
    char short_name[FS_ALIAS_SIZE];
    DWORD error = ERROR_SUCCESS;
    uint32_t length = 0;
    uint32_t at = 0;
    int32_t part;

    switch (served_name(lpszLongPath, look, &error)) {
    case NameRefused:
        thread_set_last_error(error);
        return 0;
    case NameUnserved:
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return 0;
    case NameServed:
    default:
        break;
    }
    if (process_user_string(given, sizeof(given), lpszLongPath) != UserAccessOk) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    /* Where the names are looked up from, and what of the given path stays as it is. */
    const char *current = process_current_directory();

    if (given[1] == ':') {
        at = given[2] == '\\' || given[2] == '/' ? 3U : 2U;

        const char drive[4] = {given[0], ':', at == 3 ? '\\' : '.', '\0'};

        if (process_path_full(drive, look, &part) != FilePathOk) {
            thread_set_last_error(ERROR_PATH_NOT_FOUND);
            return 0;
        }
        look[0] = (char) (given[0] & ~0x20);
    } else if (given[0] == '\\' || given[0] == '/') {
        at = 1;
        look[0] = current[0];
        look[1] = ':';
        look[2] = '\\';
        look[3] = '\0';
    } else {
        memcpy(look, current, strlen(current) + 1);
    }
    put_name(out, &length, given, at);

    while (given[at] != '\0') {
        uint32_t start = at;

        while (given[at] != '\0' && given[at] != '\\' && given[at] != '/') {
            at++;
        }

        uint32_t name_length = at - start;
        bool dots = (name_length == 1 && given[start] == '.') ||
                    (name_length == 2 && given[start] == '.' && given[start + 1] == '.');
        char name[FILE_PATH_MAX];

        memcpy(name, given + start, name_length);
        name[name_length] = '\0';
        if (name_length != 0) {
            if (file_path_full(look, name, next, &part) != FilePathOk) {
                thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
                return 0;
            }
            memcpy(look, next, strlen(next) + 1);
            if (!dots) {
                error = short_name_of(look, short_name, sizeof(short_name));
                if (error != ERROR_SUCCESS) {
                    thread_set_last_error(error == ERROR_NOT_READY ? ERROR_NOT_READY
                                                                   : ERROR_PATH_NOT_FOUND);
                    return 0;
                }
            }
            if (!put_name(out, &length, dots ? name : short_name,
                          dots ? name_length : strlen(short_name))) {
                thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
                return 0;
            }
        }
        if (given[at] != '\0') {
            put_name(out, &length, "\\", 1);
            at++;
        }
    }

    if (cchBuffer <= length) {
        return length + 1;
    }
    if (!process_copy_out(lpszShortPath, out, length + 1)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return length;
}

/* A handle that names no search is invalid (Q56DIR close2), and past the last entry 18. */
DWORD kernel32_search_next(DWORD handle, FsFindEntry *entry_out)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);
    volume_result_t result;

    if (entry == NULL || entry->type != Win32HandleFind) {
        return ERROR_INVALID_HANDLE;
    }

    const FileObject *find = entry->object;

    /* A device's search found it alone, and ends as a search does (PROVISIONAL). */
    if (find->device != FILE_DEVICE_NONE) {
        return ERROR_NO_MORE_FILES;
    }

    /* A search an unmount closed, or a server that ended since, finds nothing more (ADR-183). */
    FsSlot *slot = file_object_current(find) ? volume_begin(find->drive, &result) : NULL;

    if (slot != NULL && !file_object_current(find)) {
        volume_end(slot);
        slot = NULL;
    }
    if (slot == NULL) {
        return ERROR_NOT_READY;
    }
    slot->op = FS_OP_FIND_NEXT;
    slot->arguments[0] = find->open;

    DWORD error = volume_ask(slot) == VolumeAnswered ? slot->error : ERROR_NOT_READY;

    if (error == ERROR_SUCCESS && !found_entry(slot)) {
        error = ERROR_GEN_FAILURE;
    }
    if (error == ERROR_SUCCESS) {
        memcpy(entry_out, slot->data, sizeof(*entry_out));
    }
    volume_end(slot);

    return error;
}

BOOL WINAPI k32_FindNextFileA(DWORD hFindFile, void *lpFindFileData)
{
    FsFindEntry entry;

    if (!begin_find_data(lpFindFileData)) {
        return answered(ERROR_INVALID_PARAMETER);
    }

    DWORD error = kernel32_search_next(hFindFile, &entry);

    if (error == ERROR_SUCCESS && !put_find_data(&entry, lpFindFileData)) {
        error = ERROR_NOACCESS;
    }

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
