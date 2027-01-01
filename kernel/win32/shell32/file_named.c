/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "file_named.h"

#include <stddef.h>

#include "libk.h"

/* "X:\" */
#define ROOT_LENGTH 3U

static bool is_separator(char c)
{
    return c == '\\' || c == '/';
}

/* "X:\", or "\" for the drive the program is on. */
static bool is_root_itself(const char *given)
{
    const char *after = given[0] != '\0' && given[1] == ':' ? given + 2 : given;

    return is_separator(after[0]) && after[1] == '\0';
}

/* Where the last name of the first length characters begins. */
static size_t last_name(const char *given, size_t length)
{
    while (length != 0 && !is_separator(given[length - 1])) {
        length--;
    }

    return length;
}

/*
 * A name with no drive and no root that is dots to its end: Windows 95 hands
 * it on as it is and answers 161 for "." and 5 for "..", "SUB\.." and "..\.",
 * whatever it has deleted by then (Q138NAME). One of them at the end of a path
 * from the root is resolved there as anywhere.
 */
static file_named_t dots_of(const char *given)
{
    size_t length = strlen(given);
    size_t name = last_name(given, length);

    if (is_separator(given[0]) || (given[0] != '\0' && given[1] == ':')) {
        return FileNamedEntry;
    }
    /* A "." after another name adds nothing to it. */
    while (length - name == 1 && given[name] == '.' && name != 0) {
        length = name - 1;
        name = last_name(given, length);
    }
    if (length - name == 1 && given[name] == '.') {
        return FileNamedHere;
    }

    return length - name == 2 && given[name] == '.' && given[name + 1] == '.' ? FileNamedAbove
                                                                              : FileNamedEntry;
}

static bool is_pattern(const char *full)
{
    for (; *full != '\0'; full++) {
        if (*full == '*' || *full == '?') {
            return true;
        }
    }

    return false;
}

file_named_t file_named(const char *given, const char *full, char plain[FILE_PATH_MAX])
{
    size_t length = strlen(full);
    file_named_t dots = dots_of(given);

    if (length < ROOT_LENGTH || (given[1] == ':' && given[2] == '\0')) {
        return FileNamedNothing;
    }
    if (dots != FileNamedEntry) {
        return dots;
    }
    if (length == ROOT_LENGTH) {
        return is_root_itself(given) ? FileNamedRoot : FileNamedNothing;
    }
    if (full[ROOT_LENGTH] == '\\' || full[length - 1] == '\\') {
        return FileNamedNothing;
    }
    if (is_pattern(full)) {
        return FileNamedPattern;
    }

    return file_path_plain(full, plain) ? FileNamedEntry : FileNamedNothing;
}
