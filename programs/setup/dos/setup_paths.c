/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "setup_paths.h"

#include "setup_text.h"

bool setup_paths_aside(const char *path, char *out, uint32_t size)
{
    SetupOutput output = {out, size, 0, false};
    uint32_t length = setup_text_length(path);

    if (length < 3 || setup_text_small(path[0]) != 'c' || path[1] != ':' || path[2] != '\\') {
        return false;
    }
    setup_text_put_string(&output, SETUP_PATHS_ASIDE);
    setup_text_put(&output, path + 2, length - 2 + 1);

    return !output.overrun;
}

bool setup_paths_folder(const char *path, uint32_t depth, char *out, uint32_t size)
{
    uint32_t length = setup_text_length(path);
    uint32_t seen = 0;

    /* Past the root's backslash, each further one ends a folder the path goes through. */
    for (uint32_t at = 3; at < length; at++) {
        if (path[at] != '\\') {
            continue;
        }
        if (seen++ == depth) {
            SetupSpan folder = {0, at};

            return setup_text_copy(path, folder, out, size);
        }
    }

    return false;
}

/* What DOS takes in a short name, letters and digits apart. */
static bool name_character(char c)
{
    static const char others[] = "_-$~!#%&@^'(){}`";

    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) {
        return true;
    }
    for (uint32_t i = 0; others[i] != '\0'; i++) {
        if (c == others[i]) {
            return true;
        }
    }

    return false;
}

bool setup_paths_entry(const char *entry)
{
    uint32_t base = 0;
    uint32_t extension = 0;
    bool dotted = false;

    for (uint32_t at = 0;; at++) {
        char c = entry[at];

        if (c == '\\' || c == '\0') {
            if (base == 0 || (dotted && extension == 0)) {
                return false;
            }
            if (c == '\0') {
                return true;
            }
            base = 0;
            extension = 0;
            dotted = false;
        } else if (c == '.') {
            if (dotted || base == 0) {
                return false;
            }
            dotted = true;
        } else if (!name_character(c) || (dotted ? ++extension > 3 : ++base > 8)) {
            return false;
        }
    }
}

setup_copy_t setup_paths_copy(bool target_exists, bool aside_exists)
{
    if (!target_exists) {
        return SetupCopyNew;
    }

    return aside_exists ? SetupCopyOver : SetupCopyAside;
}
