/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A DOS program's searches (ADR-375). DOS keeps one in 21 bytes of the
 * program's own, its transfer area's first or an FCB's: the name as eleven
 * characters, the attributes, the entry it stands at and the folder's first
 * cluster. So a program has as many under way as it likes, goes on with any
 * of them at any time, and never says that it is through with one. Here that
 * record holds the folder's number in place of its cluster, and all that a
 * search needs to go on. The system's searches are few and have to be ended:
 * they are lent to those used last, and one that lost its own is begun again
 * where it stands. Pure.
 */

#include "dos.h"

#include <stddef.h>

#include "dos_calls.h"

#define NAME_SIZE 8U
#define EXTENSION_SIZE 3U

/* The folders searched, a block as they are needed; one with an empty path is still free. */
#define FOLDERS_A_BLOCK 31U

struct DosFolders
{
    struct DosFolders *next;
    char paths[FOLDERS_A_BLOCK][DOS_PATH_SIZE];
};

static uint16_t get_word(const uint8_t *record, uint32_t at)
{
    return (uint16_t) (record[at] | (record[at + 1U] << 8));
}

static void put_word(uint8_t *record, uint32_t at, uint32_t value)
{
    record[at] = (uint8_t) (value & 0xFFU);
    record[at + 1U] = (uint8_t) ((value >> 8) & 0xFFU);
}

/* How much of a path is its folder, the last separator included. */
static uint32_t folder_length(const char *path)
{
    uint32_t length = 0;

    for (uint32_t at = 0; path[at] != '\0'; at++) {
        if (path[at] == '\\' || path[at] == '/' || path[at] == ':') {
            length = at + 1U;
        }
    }

    return length;
}

bool dos_wildcards(const char *path)
{
    for (; *path != '\0'; path++) {
        if (*path == '*' || *path == '?') {
            return true;
        }
    }

    return false;
}

void dos_template_of(const char *path, uint8_t *template)
{
    const char *name = &path[folder_length(path)];
    uint32_t at = 0;
    uint32_t limit = NAME_SIZE;

    for (uint32_t i = 0; i < DOS_TEMPLATE_SIZE; i++) {
        template[i] = ' ';
    }
    for (; *name != '\0'; name++) {
        char c = *name;

        if (c == '.') {
            at = NAME_SIZE;
            limit = DOS_TEMPLATE_SIZE;
            continue;
        }
        if (c >= 'a' && c <= 'z') {
            c = (char) (c - 'a' + 'A');
        }
        if (c == '*') {
            while (at < limit) {
                template[at++] = '?';
            }
            continue;
        }
        if (at < limit) {
            template[at++] = (uint8_t) c;
        }
    }
}

/* DOS's match: character by character, a '?' for any, the blank after a short name too. */
static bool fits(const uint8_t *template, const char *name)
{
    uint8_t of_name[DOS_TEMPLATE_SIZE];

    dos_template_of(name, of_name);
    for (uint32_t at = 0; at < DOS_TEMPLATE_SIZE; at++) {
        if (template[at] != '?' && template[at] != of_name[at]) {
            return false;
        }
    }

    return true;
}

/* A part of the template as the system is asked for it: all that starts as it does. */
static uint32_t wide_part(const uint8_t *part, uint32_t size, char *out)
{
    uint32_t length = 0;

    while (length < size && part[length] != '?' && part[length] != ' ') {
        out[length] = (char) part[length];
        length++;
    }
    if (length < size && part[length] == '?') {
        out[length++] = '*';
    }

    return length;
}

static bool next_fit(Dos *dos, uint32_t search, const uint8_t *record, DosFound *found_out,
                     uint16_t *error_out)
{
    while (dos->os->find_next(dos->os_context, search, found_out, error_out)) {
        if (fits(&record[DOS_SEARCH_TEMPLATE], found_out->name)) {
            return true;
        }
    }

    return false;
}

/*
 * The first name in a folder that the record's template fits. The system's
 * wildcards are Win32's, whose '?' is one character, so it is asked for more
 * than that. No search is left open when there is none.
 */
static bool first_fit(Dos *dos, const char *folder, uint32_t length, const uint8_t *record,
                      uint32_t *search_out, DosFound *found_out, uint16_t *error_out)
{
    const uint8_t *template = &record[DOS_SEARCH_TEMPLATE];
    char pattern[DOS_PATH_SIZE + DOS_TEMPLATE_SIZE + 2U];
    uint32_t at = 0;

    for (; at < length; at++) {
        pattern[at] = folder[at];
    }
    at += wide_part(template, NAME_SIZE, &pattern[at]);
    if (template[NAME_SIZE] != ' ') {
        pattern[at++] = '.';
        at += wide_part(&template[NAME_SIZE], EXTENSION_SIZE, &pattern[at]);
    }
    pattern[at] = '\0';
    if (!dos->os->find_first(dos->os_context, pattern, record[DOS_SEARCH_ATTRIBUTES], found_out,
                             search_out, error_out)) {
        *search_out = 0;
        return false;
    }
    if (fits(template, found_out->name) ||
        next_fit(dos, *search_out, record, found_out, error_out)) {
        return true;
    }
    dos->os->find_close(dos->os_context, *search_out);
    *search_out = 0;

    return false;
}

/*
 * A path's folder from its drive's root on, so that it is the same one when
 * the program is somewhere else; false when it is too long for that.
 */
static bool root_folder(const Dos *dos, const char *path, uint32_t length, char *folder)
{
    uint8_t drive = dos_drive_of(dos, path);
    uint32_t from = length >= 2U && path[1] == ':' ? 2U : 0;
    uint32_t to = 3;
    uint16_t error;

    folder[0] = (char) ('A' + drive);
    folder[1] = ':';
    folder[2] = '\\';
    folder[3] = '\0';
    if (from < length && (path[from] == '\\' || path[from] == '/')) {
        from++;
    } else if (dos->os->dir_get == NULL ||
               !dos->os->dir_get(dos->os_context, (uint8_t) (drive + 1U), false, &folder[3],
                                 DOS_PATH_SIZE - 4U, &error)) {
        return false;
    } else if (folder[3] != '\0') {
        while (folder[to] != '\0') {
            to++;
        }
        folder[to++] = '\\';
    }
    if (to + (length - from) >= DOS_PATH_SIZE) {
        return false;
    }
    while (from < length) {
        folder[to++] = path[from++];
    }
    folder[to] = '\0';

    return true;
}

static bool same_path(const char *a, const char *b)
{
    while (*a != '\0' && *a == *b) {
        a++;
        b++;
    }

    return *a == *b;
}

/* A folder's number, from 1, a new one's at the end; 0 when there is no memory for it. */
static uint16_t number_of(Dos *dos, const char *folder)
{
    DosFolders **block = &dos->folders;

    for (uint32_t first = 1; first + FOLDERS_A_BLOCK <= 0x10000U; first += FOLDERS_A_BLOCK) {
        if (*block == NULL && dos->os->memory != NULL) {
            *block = dos->os->memory(dos->os_context, sizeof(**block));
        }
        if (*block == NULL) {
            return 0;
        }
        for (uint32_t at = 0; at < FOLDERS_A_BLOCK; at++) {
            char *path = (*block)->paths[at];

            if (path[0] == '\0') {
                for (uint32_t i = 0; i == 0 || folder[i - 1U] != '\0'; i++) {
                    path[i] = folder[i];
                }
            }
            if (same_path(path, folder)) {
                return (uint16_t) (first + at);
            }
        }
        block = &(*block)->next;
    }

    return 0;
}

/* The folder of a number; NULL for one that no folder has. */
static const char *folder_of(const Dos *dos, uint16_t number)
{
    const DosFolders *block = dos->folders;
    uint32_t at = number - 1U;

    if (number == 0) {
        return NULL;
    }
    while (block != NULL && at >= FOLDERS_A_BLOCK) {
        block = block->next;
        at -= FOLDERS_A_BLOCK;
    }

    return block != NULL && block->paths[at][0] != '\0' ? block->paths[at] : NULL;
}

static void take_back(Dos *dos, DosLent *lent)
{
    if (lent->search != 0) {
        dos->os->find_close(dos->os_context, lent->search);
        lent->search = 0;
    }
}

/* Room for one of the system's searches: the one not used for the longest is ended for it. */
static DosLent *make_room(Dos *dos)
{
    DosLent *room = &dos->lent[0];

    for (uint32_t at = 1; at < DOS_SEARCHES && room->search != 0; at++) {
        DosLent *lent = &dos->lent[at];

        if (lent->search == 0 || dos->search_uses - lent->used > dos->search_uses - room->used) {
            room = lent;
        }
    }
    take_back(dos, room);

    return room;
}

/* The system's search that stands where the record does: a copy of a record may lag behind it. */
static DosLent *lent_to(Dos *dos, const uint8_t *record)
{
    for (uint32_t at = 0; at < DOS_SEARCHES; at++) {
        DosLent *lent = &dos->lent[at];

        if (lent->search != 0 && lent->id == get_word(record, DOS_SEARCH_LENT) &&
            lent->folder == get_word(record, DOS_SEARCH_FOLDER) &&
            lent->entry == get_word(record, DOS_SEARCH_ENTRY)) {
            return lent;
        }
    }

    return NULL;
}

/* A name in the two bytes that the record has left for it. */
static uint16_t mark_of(const char *name)
{
    uint32_t mark = 0;

    for (; *name != '\0'; name++) {
        mark = mark * 31U + (uint8_t) *name;
    }

    return (uint16_t) (mark ^ (mark >> 16));
}

/* The search has given a name, its record's entry the name's place among them all. */
static void stand_at(Dos *dos, DosLent *lent, uint8_t *record, uint16_t entry, const char *name)
{
    put_word(record, DOS_SEARCH_ENTRY, entry);
    put_word(record, DOS_SEARCH_LENT, lent->id);
    put_word(record, DOS_SEARCH_MARK, mark_of(name));
    lent->entry = entry;
    lent->folder = get_word(record, DOS_SEARCH_FOLDER);
    lent->used = ++dos->search_uses;
}

/*
 * The next name of a search that has none of the system's: begun again, and
 * on past the name that it gave last. That is the one at its entry. Where it
 * is not, files have come or gone, and it is the first one with its mark; and
 * where there is none, the search starts over, since a program that deletes
 * what it finds has left nothing before it.
 */
static bool go_on(Dos *dos, const char *folder, const uint8_t *record, uint32_t *search_out,
                  DosFound *found_out, uint16_t *error_out)
{
    uint32_t length = folder_length(folder);
    uint32_t past = 0;

    if (!first_fit(dos, folder, length, record, search_out, found_out, error_out)) {
        return false;
    }
    for (uint32_t at = 0;; at++) {
        if (mark_of(found_out->name) == get_word(record, DOS_SEARCH_MARK)) {
            if (at == get_word(record, DOS_SEARCH_ENTRY)) {
                return next_fit(dos, *search_out, record, found_out, error_out);
            }
            past = past == 0 ? at + 1U : past;
        }
        if (!next_fit(dos, *search_out, record, found_out, error_out)) {
            break;
        }
    }
    dos->os->find_close(dos->os_context, *search_out);
    if (!first_fit(dos, folder, length, record, search_out, found_out, error_out)) {
        return false;
    }
    for (; past != 0; past--) {
        if (!next_fit(dos, *search_out, record, found_out, error_out)) {
            return false;
        }
    }

    return true;
}

bool dos_search_first(Dos *dos, const char *pattern, uint8_t attributes, uint8_t *record,
                      DosFound *found_out, uint16_t *error_out)
{
    char folder[DOS_PATH_SIZE];
    uint32_t length = folder_length(pattern);
    uint32_t search = 0;

    dos_template_of(pattern, &record[DOS_SEARCH_TEMPLATE]);
    record[DOS_SEARCH_ATTRIBUTES] = attributes;
    for (uint32_t at = DOS_SEARCH_ENTRY; at < DOS_SEARCH_BYTES; at++) {
        record[at] = 0;
    }
    /* A whole name is all that one finds: a program copying a folder asks for each of its files. */
    if (!dos_wildcards(&pattern[length])) {
        if (!dos->os->find_first(dos->os_context, pattern, attributes, found_out, &search,
                                 error_out)) {
            return false;
        }
        dos->os->find_close(dos->os_context, search);
        return true;
    }

    DosLent *lent = make_room(dos);

    if (!first_fit(dos, pattern, length, record, &lent->search, found_out, error_out)) {
        return false;
    }
    if (root_folder(dos, pattern, length, folder)) {
        put_word(record, DOS_SEARCH_FOLDER, number_of(dos, folder));
    }
    lent->id = ++dos->searches_lent;
    stand_at(dos, lent, record, 0, found_out->name);

    return true;
}

bool dos_search_next(Dos *dos, uint8_t *record, DosFound *found_out, uint16_t *error_out)
{
    const char *folder = folder_of(dos, get_word(record, DOS_SEARCH_FOLDER));
    DosLent *lent = lent_to(dos, record);
    bool found;

    *error_out = DOS_ERROR_NO_MORE_FILES;
    if (lent != NULL) {
        found = next_fit(dos, lent->search, record, found_out, error_out);
    } else if (folder != NULL) {
        lent = make_room(dos);
        lent->id = ++dos->searches_lent;
        found = go_on(dos, folder, record, &lent->search, found_out, error_out);
    } else {
        return false;
    }
    if (!found) {
        take_back(dos, lent);
        return false;
    }
    stand_at(dos, lent, record, (uint16_t) (get_word(record, DOS_SEARCH_ENTRY) + 1U),
             found_out->name);

    return true;
}
