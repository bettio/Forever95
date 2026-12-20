/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The shortcut PROGMAN's AddItem makes, written for SHELL.EXE's server by its
 * private call (ADR-230): the target's attributes, times, size and item ID
 * list gathered as SHAddToRecentDocs gathers a document's, and the
 * arguments, working directory, icon, show command and hot key as the
 * server gives them (98P2:30-45). A target that is not there still gets its
 * link, its last item made from its name.
 */

#include "shell32.h"

#include "file.h"
#include "idlist.h"
#include "kernel32.h"
#include "libk.h"
#include "link_write.h"
#include "process.h"

#define ITEM_LIST_MAX 512U
/* The most of a link the Start menu reads (start.c). */
#define ITEM_LINK_MAX 2048U

/*
 * What the server hands over: five paths, then the icon's index, the show
 * command and the hot key, then a description (OLE32's shell link, ADR-289).
 */
typedef struct
{
    char link[FILE_PATH_MAX];
    char target[FILE_PATH_MAX];
    char arguments[FILE_PATH_MAX];
    char working[FILE_PATH_MAX];
    char icon[FILE_PATH_MAX];
    int32_t icon_index;
    uint32_t show;
    uint32_t hot_key;
    char description[FILE_PATH_MAX];
} ItemLinkRequest;

static const char *last_name(const char *full)
{
    const char *last = full + strlen(full);

    while (last != full && last[-1] != '\\') {
        last--;
    }

    return last;
}

static void put_filetime(uint32_t out[2], FILETIME time)
{
    out[0] = time.dwLowDateTime;
    out[1] = time.dwHighDateTime;
}

static void terminate(char *text)
{
    text[FILE_PATH_MAX - 1] = '\0';
}

DWORD shell32_item_link(DWORD request)
{
    static ItemLinkRequest asked;
    static uint8_t list[ITEM_LIST_MAX];
    static uint8_t bytes[ITEM_LINK_MAX];
    char link_folder[FILE_PATH_MAX];
    char target_folder[FILE_PATH_MAX];
    const char *name;
    FsFindEntry entry;
    DWORD error = ERROR_SUCCESS;
    uint32_t list_size;
    bool found;

    if (!process_copy_in(&asked, (const void *) (uintptr_t) request, sizeof(asked))) {
        return ERROR_NOACCESS;
    }
    terminate(asked.link);
    terminate(asked.target);
    terminate(asked.arguments);
    terminate(asked.working);
    terminate(asked.icon);
    terminate(asked.description);

    /* The link's folder, which its relative path starts from; the target's, for a missing one. */
    name = last_name(asked.link);
    if (name == asked.link || asked.target[0] == '\0') {
        return ERROR_INVALID_PARAMETER;
    }
    memcpy(link_folder, asked.link, (size_t) (name - asked.link - 1));
    link_folder[name - asked.link - 1] = '\0';
    name = last_name(asked.target);
    memcpy(target_folder, asked.target, (size_t) (name - asked.target));
    target_folder[name - asked.target > 3 ? name - asked.target - 1 : name - asked.target] = '\0';

    found = kernel32_entry_of(asked.target, &entry) == ERROR_SUCCESS;
    list_size = found
                    ? shell32_path_list(asked.target, IdListNamesShown, list, sizeof(list), &error)
                    : shell32_path_list_with(target_folder, name, IdListNamesShown, list,
                                             sizeof(list), &error);
    if (list_size == 0) {
        return error != ERROR_SUCCESS ? error : ERROR_PATH_NOT_FOUND;
    }

    LinkSpec spec;

    memset(&spec, 0, sizeof(spec));
    spec.target = asked.target;
    spec.id_list = list;
    spec.id_list_size = list_size;
    spec.link_folder = link_folder;
    spec.description = asked.description[0] != '\0' ? asked.description : NULL;
    spec.working_directory = asked.working[0] != '\0' ? asked.working : target_folder;
    spec.arguments = asked.arguments[0] != '\0' ? asked.arguments : NULL;
    spec.icon_location = asked.icon[0] != '\0' ? asked.icon : NULL;
    spec.icon_index = asked.icon_index;
    spec.show = asked.show;
    spec.hot_key = (uint16_t) asked.hot_key;
    spec.serial = kernel32_volume_serial((uint8_t) asked.target[0]);
    if (found) {
        spec.attributes = entry.attributes;
        spec.size = entry.size;
        put_filetime(spec.created, kernel32_filetime_of(entry.created_date, entry.created_time,
                                                        entry.created_hundredths));
        put_filetime(spec.accessed, kernel32_filetime_of(entry.accessed_date, 0, 0));
        put_filetime(spec.written, kernel32_filetime_of(entry.written_date, entry.written_time, 0));
    }

    uint32_t size = link_write(&spec, bytes, sizeof(bytes));
    bool existed;
    KernelFile file;
    char stored[FILE_PATH_MAX];
    int32_t part;

    if (size == 0) {
        return ERROR_INSUFFICIENT_BUFFER;
    }
    /*
     * The file goes where its name leads, a "." in it resolved as any file
     * call resolves one, while the relative path inside it is counted from
     * the folder as named, as Windows 95's was: an installer named its links
     * "...\Programs\.\...", and their relative paths climbed one ".." more
     * than there are folders.
     */
    if (process_path_full(asked.link, stored, &part) != FilePathOk) {
        return ERROR_INVALID_NAME;
    }
    error = kernel32_file_store(stored, bytes, size, &existed, &file);
    if (error == ERROR_SUCCESS) {
        kernel32_file_forget(&file);
    }

    return error;
}
