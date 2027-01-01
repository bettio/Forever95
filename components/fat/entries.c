/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Each request answers with the errors its own call met on Windows 95,
 * which differ from call to call for the same FatFs result: a name that is
 * not there is 2 to DeleteFileA and 3 to RemoveDirectoryA, a wildcard 2 to
 * one and 3 to CreateDirectoryA (Q55FILE del, Q56DIR mk and rm).
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "entries.h"
#include "fat.h"
#include "files.h"
#include "names.h"
#include "search.h"
#include "win32_errors.h"

#define ERROR_ALREADY_EXISTS 183U

/* What SetFileAttributesA may set; FILE_ATTRIBUTE_NORMAL alone means none of them. */
#define SETTABLE_ATTRIBUTES (AM_RDO | AM_HID | AM_SYS | AM_ARC)

/* f_stat, which reads what comes before a ':' as a drive: it is one more character no name has. */
static FRESULT find_entry(const char *path, FILINFO *info)
{
    FRESULT found = f_stat(path, info);

    return found == FR_INVALID_DRIVE ? FR_INVALID_NAME : found;
}

/* Q56DIR mk: one that is there, file or directory, 183; a wildcard, or no parent, 3. */
void entries_make_directory(FsSlot *slot, const char *path)
{
    switch (f_mkdir(path)) {
    case FR_OK:
        return;
    case FR_EXIST:
        slot->error = ERROR_ALREADY_EXISTS;
        return;
    case FR_NO_PATH:
    case FR_INVALID_NAME:
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    case FR_DENIED: {
        /*
         * Q72FLOP mk_dir: a directory with no room for another entry is 5;
         * Q77DRV md_in_full_dir and md_room: with no cluster free, 112.
         */
        DWORD free_clusters = 0;
        FATFS *fs;

        slot->error = f_getfree("", &free_clusters, &fs) == FR_OK && free_clusters == 0
                          ? ERROR_DISK_FULL
                          : ERROR_ACCESS_DENIED;
        return;
    }
    default:
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
}

/* Where a folder begins on the disk, which tells it from every other; 0 for none, and the root. */
static DWORD folder_cluster(const char *path)
{
    static DIR folder;

    if (f_opendir(&folder, path) != FR_OK) {
        return 0;
    }

    DWORD cluster = folder.obj.sclust;

    f_closedir(&folder);

    return cluster;
}

/*
 * Q56DIR rm: one that is not there 3, a file 5, one that holds anything 5;
 * a read-only or hidden directory goes as any other (rm_ro, rm_hidden).
 */
void entries_remove_directory(FsSlot *slot, const char *path)
{
    FILINFO info;
    FRESULT found = find_entry(path, &info);

    if (found != FR_OK) {
        slot->error = found == FR_NO_FILE || found == FR_NO_PATH || found == FR_INVALID_NAME
                          ? ERROR_PATH_NOT_FOUND
                          : ERROR_GEN_FAILURE;
        return;
    }
    if ((info.fattrib & AM_DIR) == 0) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    if ((info.fattrib & AM_RDO) != 0) {
        f_chmod(path, 0, AM_RDO);
    }

    DWORD cluster = folder_cluster(path);
    FRESULT removed = f_unlink(path);

    if (removed == FR_OK) {
        if (cluster != 0) {
            search_directory_gone(cluster);
        }
        return;
    }
    if ((info.fattrib & AM_RDO) != 0) {
        f_chmod(path, AM_RDO, AM_RDO);
    }
    slot->error = removed == FR_DENIED ? ERROR_ACCESS_DENIED : ERROR_GEN_FAILURE;
}

/*
 * Q55FILE del: a file open, by any open at all, or read-only, 5; a hidden
 * one goes; a directory 2, as is a wildcard; no parent 3.
 */
void entries_delete(FsSlot *slot, const char *path)
{
    FILINFO info;
    FRESULT found = find_entry(path, &info);

    if (found != FR_OK) {
        slot->error = found == FR_NO_PATH                               ? ERROR_PATH_NOT_FOUND
                      : found == FR_NO_FILE || found == FR_INVALID_NAME ? ERROR_FILE_NOT_FOUND
                                                                        : ERROR_GEN_FAILURE;
        return;
    }
    if ((info.fattrib & AM_DIR) != 0) {
        slot->error = ERROR_FILE_NOT_FOUND;
        return;
    }
    if ((info.fattrib & AM_RDO) != 0 || files_is_open(path)) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    if (f_unlink(path) != FR_OK) {
        slot->error = ERROR_ACCESS_DENIED;
    }
}

/* Whether the last name of a path holds a wildcard. */
static bool last_name_is_wild(const char *path)
{
    const char *last = path;

    for (const char *at = path; *at != '\0'; at++) {
        if (*at == '\\') {
            last = at + 1;
        }
    }

    return strchr(last, '*') != NULL || strchr(last, '?') != NULL;
}

/* How much of a path leads to a folder, whatever that is called there; 0 when none of it does. */
static uint32_t way_to(const char *path, DWORD folder)
{
    static char way[NAMES_UTF8_SIZE];

    for (uint32_t at = 0; path[at] != '\0'; at++) {
        if (at != 0 && (path[at] == '\\' || path[at] == '/')) {
            memcpy(way, path, at);
            way[at] = '\0';
            if (folder_cluster(way) == folder) {
                return at;
            }
        }
    }

    return 0;
}

/*
 * A folder to another name, with all that is in it. Not into itself (Q138ODD):
 * FatFs does not ask, and no way would lead to it any more. A file in it that
 * is open has another path from then on, by which it is deleted when it is to
 * go with its last close.
 */
static FRESULT move_folder(const char *path, const char *to)
{
    static uint32_t ways[FILES_MAX];
    static FILINFO there;
    DWORD folder = folder_cluster(path);

    if (folder == 0) {
        return FR_DENIED;
    }
    if (f_stat(to, &there) == FR_OK && folder_cluster(to) != folder) {
        return FR_EXIST;
    }
    if (way_to(to, folder) != 0) {
        return FR_DENIED;
    }
    for (uint32_t number = 0; number < FILES_MAX; number++) {
        const char *open = files_open_path(number);

        ways[number] = open != NULL ? way_to(open, folder) : 0;
    }

    FRESULT moved = f_rename(path, to);

    for (uint32_t number = 0; moved == FR_OK && number < FILES_MAX; number++) {
        if (ways[number] != 0) {
            files_folder_moved(number, ways[number], to);
        }
    }

    return moved;
}

/* A path and one of a file beside it. */
#define BESIDE_SIZE (2U * NAMES_UTF8_SIZE)

static void beside(const char *path, const char *name, char out[BESIDE_SIZE])
{
    size_t folder = strlen(path);

    while (folder != 0 && path[folder - 1] != '\\' && path[folder - 1] != '/') {
        folder--;
    }
    memcpy(out, path, folder);
    memcpy(out + folder, name, strlen(name) + 1);
}

/* A name beside another that nothing has, for a file that is on its way out. */
static FRESULT name_aside(const char *path, char aside[BESIDE_SIZE])
{
    char name[] = "~REP000.TMP";
    FILINFO info;

    for (uint32_t number = 0; number < 1000; number++) {
        name[4] = (char) ('0' + number / 100);
        name[5] = (char) ('0' + number / 10 % 10);
        name[6] = (char) ('0' + number % 10);
        beside(path, name, aside);

        FRESULT found = f_stat(aside, &info);

        if (found != FR_OK) {
            return found == FR_NO_FILE ? FR_OK : found;
        }
    }

    return FR_EXIST;
}

/*
 * A file to the name of another one that is there, which steps aside first and
 * is deleted last. Whatever fails leaves both, and by the names they had: a call
 * that says it failed may have done its work all the same, where the last write
 * of it was the one that went wrong.
 */
static FRESULT move_over(const char *path, const char *to, const char *name_there)
{
    static char aside[BESIDE_SIZE];
    static char home[BESIDE_SIZE];
    static char back[BESIDE_SIZE];
    static FILINFO info;
    FRESULT result = f_stat(path, &info);

    if (result == FR_OK) {
        beside(path, info.fname, home);
        beside(to, name_there, back);
        result = name_aside(to, aside);
    }
    if (result != FR_OK) {
        return result;
    }
    result = f_rename(to, aside);
    if (result == FR_OK) {
        result = f_rename(path, to);
    }
    if (result != FR_OK) {
        if (f_stat(path, &info) == FR_NO_FILE) {
            f_rename(to, home);
        }
        if (f_stat(to, &info) == FR_NO_FILE) {
            f_rename(aside, back);
        }
        return result;
    }
    f_chmod(aside, 0, AM_RDO);
    f_unlink(aside);

    return FR_OK;
}

/* A file to another name; with @p replaces, to that of another file that is there. */
static FRESULT move_file(const char *path, const char *to, bool replaces)
{
    static FILINFO there;

    if (!replaces || f_stat(to, &there) != FR_OK || (there.fattrib & AM_DIR) != 0 ||
        files_are_one(path, to)) {
        return f_rename(path, to);
    }

    return files_is_open(to) ? FR_LOCKED : move_over(path, to, there.fname);
}

/*
 * Q56DIR mv: onto a name that is there 183, unless it is the same file, whose
 * name may change case, or FS_MOVE_REPLACES is asked for; a file open 5; a
 * directory moves with what it holds, its files open or not (Q138ODD); a
 * missing directory on either side 3; a wildcard in the new name 2 (mv_star_to).
 */
void entries_move(FsSlot *slot, const char *path, const char *to)
{
    FILINFO info;
    FRESULT found = find_entry(path, &info);

    if (last_name_is_wild(to)) {
        slot->error = ERROR_FILE_NOT_FOUND;
        return;
    }

    if (found != FR_OK) {
        slot->error = found == FR_NO_PATH                               ? ERROR_PATH_NOT_FOUND
                      : found == FR_NO_FILE || found == FR_INVALID_NAME ? ERROR_FILE_NOT_FOUND
                                                                        : ERROR_GEN_FAILURE;
        return;
    }

    bool folder = (info.fattrib & AM_DIR) != 0;

    if (!folder && files_is_open(path)) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }
    switch (folder ? move_folder(path, to)
                   : move_file(path, to, (slot->arguments[0] & FS_MOVE_REPLACES) != 0)) {
    case FR_OK:
        return;
    case FR_EXIST:
        slot->error = ERROR_ALREADY_EXISTS;
        return;
    case FR_NO_PATH:
    case FR_INVALID_NAME:
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    case FR_DENIED:
        slot->error = ERROR_ACCESS_DENIED;
        return;
    case FR_LOCKED:
        slot->error = ERROR_SHARING_VIOLATION;
        return;
    default:
        slot->error = ERROR_GEN_FAILURE;
        return;
    }
}

/*
 * Q55FILE setattr: read-only, hidden, system and archive as given, anything
 * else dropped; FILE_ATTRIBUTE_NORMAL, alone or with nothing, clears them
 * all. A directory stays a directory; a file's name ending in '\\' is a bad
 * parameter (Q138ODD).
 */
void entries_set_attributes(FsSlot *slot, const char *path, bool folder_alone)
{
    FILINFO info;
    FRESULT found = find_entry(path, &info);

    if (found != FR_OK) {
        slot->error = fat_name_error(found);
        return;
    }
    if (folder_alone && (info.fattrib & AM_DIR) == 0) {
        slot->error = ERROR_INVALID_PARAMETER;
        return;
    }
    if (f_chmod(path, (BYTE) (slot->arguments[0] & SETTABLE_ATTRIBUTES), SETTABLE_ATTRIBUTES) !=
        FR_OK) {
        slot->error = ERROR_ACCESS_DENIED;
    }
}
