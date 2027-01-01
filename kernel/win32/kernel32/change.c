/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/* STYLE EXCEPTION: entry points keep the Windows spelling of the API they
 * implement, so the export table and the implementation read alike.
 */

#include "change.h"

#include "change_watch.h"
#include "file.h"
#include "handle_table.h"
#include "kernel32.h"
#include "libk.h"
#include "process.h"
#include "scheduler.h"
#include "shared_objects.h"
#include "thread.h"
#include "volume.h"

/*
 * Files open to write while a watch lives, whose writes signal at their
 * close. Programs keep a few open; one more is simply not watched
 * (PROVISIONAL).
 */
#define CHANGE_OPENS 16U

typedef struct
{
    const FileObject *file;
    uint32_t kinds;
    ChangePlace place;
} ChangeOpen;

static ChangeOpen opens[CHANGE_OPENS];

bool kernel32_changes_watched(void)
{
    return shared_objects_next(shared_objects_machine(), SharedObjectChange, NULL) != NULL;
}

bool kernel32_drive_watched(uint32_t letter)
{
    SharedObject *object = NULL;

    while ((object = shared_objects_next(shared_objects_machine(), SharedObjectChange, object)) !=
           NULL) {
        if ((uint8_t) object->as.change.folder[0] == letter) {
            return true;
        }
    }

    return false;
}

static void upper(char *text)
{
    for (; *text != '\0'; text++) {
        if (*text >= 'a' && *text <= 'z') {
            *text = (char) (*text - 'a' + 'A');
        }
    }
}

/*
 * The folder is found by its long names, and the entry is its name as given
 * after it, so that one made, removed or renamed away is placed as well as
 * one that is there.
 */
void kernel32_change_place(const char *full, ChangePlace *out)
{
    char folder[FILE_PATH_MAX];
    char shorter[FILE_PATH_MAX];

    out->known = false;
    if (!change_watch_folder_of(full, folder) ||
        kernel32_path_forms(folder, out->folder, shorter) != ERROR_SUCCESS) {
        return;
    }

    const char *name = full + strlen(full);

    while (name != full && name[-1] != '\\') {
        name--;
    }

    size_t length = strlen(out->folder);
    bool root = length != 0 && out->folder[length - 1] == '\\';

    if (length + 1 + strlen(name) + 1 > sizeof(out->item)) {
        return;
    }
    memcpy(out->item, out->folder, length);
    if (!root) {
        out->item[length++] = '\\';
    }
    memcpy(out->item + length, name, strlen(name) + 1);
    upper(out->folder);
    upper(out->item);
    out->known = true;
}

/* A signalled watch keeps one change more, and no others (Q98WAIT co five: n=2). */
#define CHANGE_PENDING_MAX 2U

void kernel32_change_signal(const ChangePlace *place, uint32_t kinds)
{
    SharedObject *object = NULL;

    if (!place->known) {
        return;
    }
    while ((object = shared_objects_next(shared_objects_machine(), SharedObjectChange, object)) !=
           NULL) {
        SharedChange *change = &object->as.change;
        Thread *waiter;

        if (!change_watch_hits(change->folder, change->filter, change->subtree, place->folder,
                               place->item, kinds)) {
            continue;
        }
        if (change->pending < CHANGE_PENDING_MAX) {
            change->pending++;
        }
        while ((waiter = wait_queue_pop(&change->waiters)) != NULL) {
            scheduler_wake(waiter, WAIT_OBJECT_0);
        }
    }
}

void kernel32_change_track(const FileObject *file, const char *full)
{
    for (uint32_t i = 0; i < CHANGE_OPENS; i++) {
        if (opens[i].file == NULL) {
            kernel32_change_place(full, &opens[i].place);
            if (opens[i].place.known) {
                opens[i].file = file;
                opens[i].kinds = 0;
            }
            return;
        }
    }
}

void kernel32_change_mark(const FileObject *file, uint32_t kinds)
{
    for (uint32_t i = 0; i < CHANGE_OPENS; i++) {
        if (opens[i].file == file) {
            opens[i].kinds |= kinds;
        }
    }
}

void kernel32_change_closed(const FileObject *file)
{
    for (uint32_t i = 0; i < CHANGE_OPENS; i++) {
        if (opens[i].file == file) {
            if (opens[i].kinds != 0) {
                kernel32_change_signal(&opens[i].place, opens[i].kinds);
            }
            opens[i].file = NULL;
        }
    }
}

/* Whether a path names a folder that is there, by its attributes. */
static bool is_folder(const char *full)
{
    uint32_t attributes = 0;

    if (full[3] == '\0') {
        return volume_exists((uint8_t) full[0]);
    }

    return kernel32_served_attributes(full, &attributes) == ERROR_SUCCESS &&
           (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
}

/*
 * Run 11's Q98WAIT, case by case: the filter may name bits 0x01-0x10 only
 * and not none, and the subtree flag is 0 or 1 (87); "" and a name ending in
 * '\' but a root's are 3; a bare name with no folder in it ("Q98W", its
 * folder current) is 2, though "." and "SUB\.." are folders; a file, a
 * missing folder or a wildcard are 2; past MAX_PATH, 206. A watch sets the
 * last error to 0 and starts unsignalled. Which check comes first when two
 * fail is PROVISIONAL.
 */
DWORD WINAPI k32_FindFirstChangeNotificationA(const char *lpPathName, BOOL bWatchSubtree,
                                              DWORD dwNotifyFilter)
{
    char name[FILE_PATH_MAX];
    char full[FILE_PATH_MAX];
    char folder[FILE_PATH_MAX];
    char shorter[FILE_PATH_MAX];
    int32_t part;

    if (dwNotifyFilter == 0 || (dwNotifyFilter & ~CHANGE_WATCH_FILTERS) != 0 ||
        (bWatchSubtree != FALSE && bWatchSubtree != TRUE)) {
        thread_set_last_error(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    switch (lpPathName != NULL ? process_user_string(name, sizeof(name), lpPathName)
                               : UserAccessFault) {
    case UserAccessOk:
        break;
    case UserAccessTooLong:
        thread_set_last_error(ERROR_FILENAME_EXCED_RANGE);
        return INVALID_HANDLE_VALUE;
    case UserAccessFault:
    default:
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }

    size_t length = strlen(name);
    bool rooted = length == 3 && name[1] == ':' && (name[2] == '\\' || name[2] == '/');

    if (length == 0 || ((name[length - 1] == '\\' || name[length - 1] == '/') && !rooted)) {
        thread_set_last_error(ERROR_PATH_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }

    bool bare = strcmp(name, ".") != 0 && strcmp(name, "..") != 0;

    for (size_t i = 0; i < length; i++) {
        if (name[i] == '\\' || name[i] == '/' || name[i] == ':') {
            bare = false;
        }
    }

    file_path_error_t made = process_path_full(name, full, &part);

    /* Another computer's, whether a share follows its name or not (Q138ODD). */
    if (made == FilePathRemote || (made == FilePathOk && file_path_elsewhere(full)) ||
        ((name[0] == '\\' || name[0] == '/') && (name[1] == '\\' || name[1] == '/'))) {
        thread_set_last_error(ERROR_BAD_NETPATH);
        return INVALID_HANDLE_VALUE;
    }
    if (bare || made != FilePathOk) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (!is_folder(full)) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    if (full[3] == '\0') {
        memcpy(folder, full, 4);
    } else if (kernel32_path_forms(full, folder, shorter) != ERROR_SUCCESS) {
        thread_set_last_error(ERROR_FILE_NOT_FOUND);
        return INVALID_HANDLE_VALUE;
    }
    upper(folder);

    SharedObject *object;
    bool existed;

    if (shared_objects_open(shared_objects_machine(), SharedObjectChange, "", &object, &existed) !=
        SharedObjectsOk) {
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }
    memcpy(object->as.change.folder, folder, strlen(folder) + 1);
    object->as.change.filter = dwNotifyFilter;
    object->as.change.subtree = bWatchSubtree != FALSE;
    object->as.change.pending = 0;
    wait_queue_init(&object->as.change.waiters);

    uint32_t handle = handle_table_add(process_handles(), Win32HandleChange, object);

    if (handle == WIN32_HANDLE_NONE) {
        shared_objects_release(shared_objects_machine(), object);
        thread_set_last_error(ERROR_NOT_ENOUGH_MEMORY);
        return INVALID_HANDLE_VALUE;
    }
    thread_set_last_error(ERROR_SUCCESS);

    return handle;
}

/*
 * TRUE whether or not anything signalled, with the last error 0: the watch
 * gives up one change, and stays signalled while it kept another (Q98WAIT
 * co early, five). Anything but a watch is 6.
 */
BOOL WINAPI k32_FindNextChangeNotification(DWORD hChangeHandle)
{
    SharedObject *object =
        handle_table_find_object(process_handles(), hChangeHandle, Win32HandleChange);

    if (object == NULL) {
        thread_set_last_error(ERROR_INVALID_HANDLE);
        return FALSE;
    }
    if (object->as.change.pending != 0) {
        object->as.change.pending--;
    }
    thread_set_last_error(ERROR_SUCCESS);

    return TRUE;
}

/* On Windows 95 it and CloseHandle have one address. */
BOOL WINAPI k32_FindCloseChangeNotification(DWORD hChangeHandle)
{
    return k32_CloseHandle(hChangeHandle);
}
