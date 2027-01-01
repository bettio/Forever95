/*
 * Copyright 2027 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The names DOS's calls are given, looked at before anything is looked for. A
 * DOS box of Windows 95 was asked for some eighty names by each call (Q138ODD):
 * one with a letter that no name has is refused whole, and never cut to another
 * file's; two '\' before it, or after its drive, lead to another computer; a
 * '\' at its end makes it no file's. Only what is left is cut, as 60h was seen
 * to cut (D2's C3.1): C:\ROOT.TXTS is C:\ROOT.TXT there too.
 */
#include <stddef.h>

#include "dos_calls.h"

#define NAME_SIZE 8U
#define EXTENSION_SIZE 3U

/* What is wrong with a name. */
typedef enum
{
    NameRight,
    NameEmpty,
    NameElsewhere,
    /* A letter that no name has, a second dot or a blank in front: in its last part, or before. */
    NameBad,
    NameBadFolder,
    /* '*' or '?', which only a search takes, and only in the last part. */
    NamePattern,
    NamePatternFolder,
    /* It ends in a '\', as a folder's may where a folder is entered. */
    NameOpenEnd,
    /* "X:" alone. */
    NameDrive,
    /* No more than the folder it starts from: "X:\", ".", or "X:\FO\..". */
    NameStart,
    NAME_FAULTS
} name_fault_t;

#define GOES_ON 0U
#define NO_FILE DOS_ERROR_FILE_NOT_FOUND
#define NO_PATH DOS_ERROR_PATH_NOT_FOUND
#define DENIED DOS_ERROR_ACCESS_DENIED
#define NO_MORE DOS_ERROR_NO_MORE_FILES
/* "Network path not found", which 60h alone says. */
#define NO_NETWORK 0x35U

/*
 * Opened, deleted, marked, renamed, a folder made or removed, one entered,
 * searched for, named whole. PROVISIONAL: an empty name renamed or marked, and
 * a drive or a folder alone marked or renamed.
 */
static const uint8_t errors[NAME_FAULTS][DOS_NAME_USES] = {
    [NameRight] = {GOES_ON},
    [NameEmpty] = {NO_FILE, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH},
    [NameElsewhere] = {DENIED, DENIED, DENIED, DENIED, DENIED, NO_PATH, NO_MORE, NO_NETWORK},
    [NameBad] = {NO_FILE, NO_FILE, NO_FILE, NO_FILE, NO_PATH, NO_PATH, NO_PATH, NO_FILE},
    [NameBadFolder] = {NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH},
    [NamePattern] = {NO_FILE, NO_FILE, NO_FILE, NO_FILE, NO_PATH, NO_PATH, GOES_ON, GOES_ON},
    [NamePatternFolder] = {NO_FILE, NO_FILE, NO_FILE, NO_FILE, NO_PATH, NO_PATH, NO_PATH, NO_FILE},
    [NameOpenEnd] = {NO_PATH, NO_PATH, NO_PATH, NO_PATH, NO_PATH, GOES_ON, NO_PATH, GOES_ON},
    [NameDrive] = {DENIED, NO_FILE, NO_PATH, GOES_ON, DENIED, GOES_ON, NO_PATH, GOES_ON},
    [NameStart] = {DENIED, NO_FILE, GOES_ON, GOES_ON, DENIED, GOES_ON, NO_MORE, GOES_ON},
};

static bool is_separator(char c)
{
    return c == '\\' || c == '/';
}

static bool is_one_of(char c, const char *letters)
{
    while (*letters != '\0' && *letters != c) {
        letters++;
    }

    return *letters != '\0';
}

/* Whether a letter is in no name; the calls from before long names know some more. */
static bool is_bad_letter(char c, bool long_names)
{
    return (uint8_t) c < ' ' || is_one_of(c, long_names ? "<>|" : "<>|\"+,:;=[]");
}

/* A part of a path. */
typedef enum
{
    PartNamed,
    PartHere,
    PartUp,
    PartPattern,
    PartBad
} part_t;

static part_t part_of(const char *part, uint32_t size, bool long_names)
{
    uint32_t dots = 0;
    bool pattern = false;

    for (uint32_t at = 0; at < size; at++) {
        if (is_bad_letter(part[at], long_names)) {
            return PartBad;
        }
        dots += part[at] == '.' ? 1U : 0U;
        pattern = pattern || part[at] == '*' || part[at] == '?';
    }
    if (dots == size && size <= 2U) {
        return size == 1U ? PartHere : PartUp;
    }
    if (!long_names && (dots > 1U || part[0] == ' ')) {
        return PartBad;
    }

    return pattern ? PartPattern : PartNamed;
}

static name_fault_t fault_of(const char *path, bool long_names)
{
    const char *at = path[0] != '\0' && path[1] == ':' ? path + 2 : path;
    bool rooted = is_separator(at[0]);
    uint32_t depth = 0;

    if (path[0] == '\0') {
        return NameEmpty;
    }
    if (at[0] == '\0') {
        return NameDrive;
    }
    if (rooted && is_separator(at[1])) {
        return NameElsewhere;
    }
    while (*at != '\0') {
        uint32_t size = 0;
        bool last;

        if (is_separator(*at)) {
            at++;
            if (*at == '\0') {
                return depth != 0 ? NameOpenEnd : NameStart;
            }
            continue;
        }
        while (at[size] != '\0' && !is_separator(at[size])) {
            size++;
        }
        last = at[size] == '\0';
        switch (part_of(at, size, long_names)) {
        case PartBad:
            return last ? NameBad : NameBadFolder;
        case PartPattern:
            return last ? NamePattern : NamePatternFolder;
        case PartUp:
            /* There is nothing above a root. */
            if (rooted && depth == 0) {
                return NameBadFolder;
            }
            depth -= depth != 0 ? 1U : 0U;
            break;
        case PartNamed:
            depth++;
            break;
        case PartHere:
        default:
            break;
        }
        at += size;
    }

    return depth != 0 ? NameRight : NameStart;
}

uint16_t dos_name_error(const char *path, dos_name_use_t use, bool long_names)
{
    name_fault_t fault = fault_of(path, long_names);

    /* 714Eh says 2 where 4Eh says 3. */
    if (long_names && use == DosNameSearched && (fault == NameBad || fault == NameDrive)) {
        return NO_FILE;
    }

    return errors[fault][use];
}

/* A half of a name has no blanks at its end: they fill it up on the disk. */
static uint32_t without_blanks(const char *text, uint32_t start, uint32_t length)
{
    while (length > start && text[length - 1U] == ' ') {
        length--;
    }

    return length;
}

uint32_t dos_name_cut(char *result, uint32_t length, uint32_t limit, const char *part,
                      uint32_t size, bool whole)
{
    uint32_t start = length;
    uint32_t room = NAME_SIZE;

    for (uint32_t i = 0; i < size && length < limit; i++) {
        char c = part[i];

        if (c == '.') {
            length = without_blanks(result, start, length);
            room = EXTENSION_SIZE;
            result[length++] = c;
        } else if (c == '*' && whole) {
            for (; room != 0 && length < limit; room--) {
                result[length++] = '?';
            }
        } else if (room != 0) {
            result[length++] = c >= 'a' && c <= 'z' ? (char) (c - 'a' + 'A') : c;
            room = c == '*' ? 0U : room - 1U;
        }
    }

    length = without_blanks(result, start, length);

    /* 60h says nothing of an extension that is not there; a search's "*." means just that. */
    return whole && length > start && result[length - 1U] == '.' ? length - 1U : length;
}

/* A folder that is entered may have its '\', and any number of them. */
static void drop_open_end(char *path)
{
    uint32_t root = path[0] != '\0' && path[1] == ':' ? 3U : 1U;
    uint32_t length = 0;

    while (path[length] != '\0') {
        length++;
    }
    while (length > root && is_separator(path[length - 1U])) {
        path[--length] = '\0';
    }
}

bool dos_name_at(Vm *vm, uint16_t segment, uint32_t offset, dos_name_use_t use, char *path,
                 uint16_t *error_out)
{
    uint32_t from = 0;
    uint32_t to = 0;
    uint32_t start;

    if (!dos_path_at(vm, segment, offset, path)) {
        *error_out = errors[NameBad][use];
        return false;
    }
    *error_out = dos_name_error(path, use, false);
    if (*error_out != GOES_ON) {
        return false;
    }
    if (path[0] != '\0' && path[1] == ':') {
        from = 2;
        to = 2;
    }
    start = to;
    while (path[from] != '\0') {
        uint32_t size = 0;
        part_t part;

        while (path[from + size] != '\0' && !is_separator(path[from + size])) {
            size++;
        }
        if (size == 0) {
            path[to++] = path[from++];
            continue;
        }
        part = part_of(&path[from], size, false);
        if (part == PartUp || (part == PartHere && to == start)) {
            for (uint32_t i = 0; i < size; i++) {
                path[to++] = path[from + i];
            }
        } else if (part != PartHere) {
            to = dos_name_cut(path, to, DOS_PATH_SIZE, &path[from], size, false);
        } else if (path[from + size] != '\0') {
            /* A "." says nothing of what is before it, be it a file: it goes with its '\'. */
            size++;
        } else if (to > start + 1U) {
            to--;
        }
        from += size;
    }
    path[to] = '\0';
    if (use == DosNameEntered) {
        drop_open_end(path);
    }

    return true;
}

bool dos_long_name_at(Vm *vm, uint16_t segment, uint32_t offset, dos_name_use_t use, char *path,
                      uint32_t size, uint16_t *error_out)
{
    if (!dos_text_at(vm, segment, offset, path, size)) {
        *error_out = DOS_ERROR_PATH_NOT_FOUND;
        return false;
    }
    *error_out = dos_name_error(path, use, true);
    if (*error_out != GOES_ON) {
        return false;
    }
    if (use == DosNameEntered) {
        drop_open_end(path);
    }

    return true;
}
