/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "file_title.h"

#include <stdbool.h>

static bool is_separator(char value)
{
    return value == '\\' || value == '/';
}

/* Characters no Windows 95 name may hold (PROVISIONAL: only the wildcards were measured). */
static bool is_invalid(char value)
{
    return (unsigned char) value < 0x20 || value == '"' || value == '<' || value == '>' ||
           value == '|';
}

int32_t file_title_start(const char *path, uint32_t length)
{
    uint32_t start = 0;

    if (length == 0) {
        return FILE_TITLE_EMPTY;
    }
    if (is_separator(path[length - 1]) || path[length - 1] == ':') {
        return FILE_TITLE_DIRECTORY;
    }

    for (uint32_t index = 0; index < length; index++) {
        if (is_invalid(path[index]) || (path[index] == ':' && index != 1)) {
            return FILE_TITLE_INVALID_CHARACTER;
        }
        if (is_separator(path[index]) || path[index] == ':') {
            start = index + 1;
        }
    }
    for (uint32_t index = 0; index < length; index++) {
        if (path[index] == '*' || path[index] == '?') {
            return index < start ? FILE_TITLE_WILDCARD_IN_DIRECTORY : FILE_TITLE_WILDCARD;
        }
    }

    return (int32_t) start;
}
