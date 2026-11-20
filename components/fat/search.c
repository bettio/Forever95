/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A search reads its directory with FatFs and keeps what matches its pattern
 * (Q56DIR find, Q69NAME wild). FatFs reads no "." or ".." entry, so a
 * subdirectory's two come first from here, as Windows 95 listed them; the
 * root has none (Q69NAME 276). Their times are the directory's own
 * (PROVISIONAL: FatFs reads neither entry, so their own stamps are not had).
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "match.h"
#include "names.h"
#include "search.h"
#include "win32_errors.h"

#define ERROR_NO_MORE_FILES 18U

typedef struct
{
    bool in_use;
    uint32_t generation;
    DIR directory;
    /* The pattern, in ANSI as the program gave it. */
    char pattern[FS_NAME_SIZE];
    /* The directory's own entry, for its dot entries' times. */
    FILINFO itself;
    /* How many of "." and ".." are still to come. */
    uint32_t dots;
    /* Its directory was removed under it: it finds nothing more (Q69NAME it 21, 22). */
    bool gone;
} FatSearch;

static FatSearch searches[SEARCHES_MAX];
static FILINFO found;
static char directory_path[NAMES_UTF8_SIZE];
static char long_name[FS_NAME_SIZE];
static char alias[FS_ALIAS_SIZE];

/* The generations a search's name holds, above its slot's 8 bits. */
#define SEARCH_GENERATIONS 0x00FFFFFFU

static uint32_t search_id(const FatSearch *search)
{
    return (search->generation << 8) | (uint32_t) (search - searches);
}

static FatSearch *search_of(FsSlot *slot)
{
    uint32_t index = slot->arguments[0] & 0xFFU;

    if (index >= SEARCHES_MAX || !searches[index].in_use ||
        searches[index].generation != slot->arguments[0] >> 8) {
        slot->error = ERROR_INVALID_HANDLE;
        return NULL;
    }

    return &searches[index];
}

static void put_entry(FsSlot *slot, const FILINFO *info, const char *name, const char *alt)
{
    FsFindEntry *entry = (FsFindEntry *) slot->data;

    memset(entry, 0, sizeof(*entry));
    /*
     * A file with no attribute is found with none (Q93WRAR tree: B.DAT 0),
     * where GetFileAttributesA reads it as FILE_ATTRIBUTE_NORMAL (Q55FILE).
     */
    entry->attributes = info->fattrib;
    entry->created_date = info->crdate;
    entry->created_time = info->crtime;
    entry->created_hundredths = info->crtime10;
    entry->accessed_date = info->acdate;
    entry->written_date = info->fdate;
    entry->written_time = info->ftime;
    entry->size = (uint32_t) info->fsize;
    memcpy(entry->name, name, strlen(name) + 1);
    memcpy(entry->alias, alt, strlen(alt) + 1);
    slot->data_length = sizeof(*entry);
}

/* The next entry that matches, into the slot; false past the last. */
static bool next_match(FatSearch *search, FsSlot *slot)
{
    if (search->gone) {
        return false;
    }
    while (search->dots != 0) {
        const char *dot = search->dots == 2 ? "." : "..";

        search->dots--;
        if (match_entry(search->pattern, dot, NULL)) {
            put_entry(slot, &search->itself, dot, "");
            ((FsFindEntry *) slot->data)->size = 0;
            return true;
        }
    }
    for (;;) {
        if (f_readdir(&search->directory, &found) != FR_OK || found.fname[0] == '\0') {
            return false;
        }
        names_from_utf8(found.fname, long_name, sizeof(long_name));
        names_from_utf8(found.altname, alias, sizeof(alias));
        if (match_entry(search->pattern, long_name, alias[0] != '\0' ? alias : NULL)) {
            put_entry(slot, &found, long_name, alias);
            return true;
        }
    }
}

static char *last_separator(char *name)
{
    char *last = NULL;

    for (; *name != '\0'; name++) {
        if (*name == '\\') {
            last = name;
        }
    }

    return last;
}

static FatSearch *free_search(void)
{
    for (uint32_t i = 0; i < SEARCHES_MAX; i++) {
        if (!searches[i].in_use) {
            return &searches[i];
        }
    }

    return NULL;
}

/*
 * Q56DIR find: a directory that is not there is 3, a pattern nothing matches
 * 2, and so is an empty one, which names the root itself ("C:\\"); a name
 * ending in '\\' names no pattern, 3 (sub_slash). Q77DRV lfd: a pattern
 * longer than a long name may be is 5, as an open of that name is.
 */
void search_first(FsSlot *slot)
{
    char *name = slot->name;
    char *last;

    name[FS_NAME_SIZE - 1] = '\0';
    last = last_separator(name);
    if (last == NULL) {
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    }
    if (last[1] == '\0') {
        slot->error = last == name ? ERROR_FILE_NOT_FOUND : ERROR_PATH_NOT_FOUND;
        return;
    }
    if (strlen(last + 1) > FF_MAX_LFN) {
        slot->error = ERROR_ACCESS_DENIED;
        return;
    }

    FatSearch *search = free_search();

    if (search == NULL) {
        slot->error = ERROR_TOO_MANY_OPEN_FILES;
        return;
    }
    memcpy(search->pattern, last + 1, strlen(last + 1) + 1);
    *last = '\0';
    if (!names_to_utf8(name[0] != '\0' ? name : "\\", directory_path, sizeof(directory_path))) {
        slot->error = ERROR_INVALID_NAME;
        return;
    }
    search->dots = 0;
    search->gone = false;
    if (name[0] != '\0') {
        if (f_stat(directory_path, &search->itself) != FR_OK ||
            (search->itself.fattrib & AM_DIR) == 0) {
            slot->error = ERROR_PATH_NOT_FOUND;
            return;
        }
        search->dots = 2;
    }
    if (f_opendir(&search->directory, directory_path) != FR_OK) {
        slot->error = ERROR_PATH_NOT_FOUND;
        return;
    }
    if (!next_match(search, slot)) {
        f_closedir(&search->directory);
        slot->error = ERROR_FILE_NOT_FOUND;
        return;
    }
    search->in_use = true;
    search->generation = (search->generation + 1) & SEARCH_GENERATIONS;
    slot->results[0] = search_id(search);
}

void search_next(FsSlot *slot)
{
    FatSearch *search = search_of(slot);

    if (search != NULL && !next_match(search, slot)) {
        slot->error = ERROR_NO_MORE_FILES;
    }
}

void search_close(FsSlot *slot)
{
    FatSearch *search = search_of(slot);

    if (search != NULL) {
        f_closedir(&search->directory);
        search->in_use = false;
    }
}

void search_close_all(void)
{
    for (uint32_t i = 0; i < SEARCHES_MAX; i++) {
        if (searches[i].in_use) {
            f_closedir(&searches[i].directory);
            searches[i].in_use = false;
        }
    }
}

void search_directory_gone(DWORD cluster)
{
    for (uint32_t i = 0; i < SEARCHES_MAX; i++) {
        if (searches[i].in_use && searches[i].directory.obj.sclust == cluster) {
            searches[i].gone = true;
        }
    }
}
