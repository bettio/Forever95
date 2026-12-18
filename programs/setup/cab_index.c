/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "cab_index.h"

static char small(char c)
{
    return c >= 'A' && c <= 'Z' ? (char) (c - 'A' + 'a') : c;
}

static bool same_name(const char *a, const char *b)
{
    while (*a != '\0' && small(*a) == small(*b)) {
        a++;
        b++;
    }

    return small(*a) == small(*b);
}

void cab_index_start(CabIndex *index, CabIndexEntry *room, uint32_t capacity)
{
    index->entries = room;
    index->capacity = capacity;
    index->count = 0;
    index->overrun = false;
}

cab_result_t cab_index_add(CabIndex *index, const CabCabinet *cabinet, uint32_t number)
{
    uint32_t cursor = 0;
    CabFile file;

    for (uint32_t i = 0; i < cabinet->files_len; i++) {
        cab_result_t result = cab_file(cabinet, &cursor, &file);
        uint32_t folder = file.folder;

        if (result != CabOk) {
            return result;
        }
        if (folder == CAB_FOLDER_FROM_PREVIOUS || folder == CAB_FOLDER_BOTH) {
            continue;
        }
        /* One that goes on into the next cabinet starts in this one's last folder. */
        if (folder == CAB_FOLDER_TO_NEXT) {
            folder = cabinet->folders_len - 1U;
        }
        if (index->count == index->capacity) {
            index->overrun = true;
            continue;
        }

        CabIndexEntry *entry = &index->entries[index->count++];
        uint32_t at = 0;

        while (file.name[at] != '\0' && at + 1 < CAB_INDEX_NAME_SIZE) {
            entry->name[at] = file.name[at];
            at++;
        }
        entry->name[at] = '\0';
        entry->cabinet = number;
        entry->folder = folder;
        entry->offset = file.offset;
        entry->size = file.size;
    }

    return CabOk;
}

const CabIndexEntry *cab_index_find(const CabIndex *index, const char *name)
{
    for (uint32_t i = 0; i < index->count; i++) {
        if (same_name(index->entries[i].name, name)) {
            return &index->entries[i];
        }
    }

    return 0;
}

static bool before(const CabIndexEntry *a, const CabIndexEntry *b)
{
    if (a->cabinet != b->cabinet) {
        return a->cabinet < b->cabinet;
    }
    if (a->folder != b->folder) {
        return a->folder < b->folder;
    }

    return a->offset < b->offset;
}

/* An insertion sort: a few dozen files at most. */
void cab_index_order(const CabIndexEntry **files, uint32_t count)
{
    for (uint32_t i = 1; i < count; i++) {
        const CabIndexEntry *moving = files[i];
        uint32_t at = i;

        while (at > 0 && before(moving, files[at - 1])) {
            files[at] = files[at - 1];
            at--;
        }
        files[at] = moving;
    }
}
