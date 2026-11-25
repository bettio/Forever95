/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "change_watch.h"

#include "libk.h"

/* Whether folder is watched itself or lies below it; a root ends in '\' already. */
static bool below(const char *watched, const char *folder)
{
    size_t length = strlen(watched);

    if (strncmp(watched, folder, length) != 0) {
        return false;
    }

    return folder[length] == '\\' || (length != 0 && watched[length - 1] == '\\');
}

bool change_watch_hits(const char *watched, uint32_t filter, bool subtree, const char *folder,
                       const char *item, uint32_t kinds)
{
    if ((filter & kinds) == 0) {
        return false;
    }
    if (item != NULL && strcmp(item, watched) == 0) {
        return true;
    }
    if (strcmp(folder, watched) == 0) {
        return true;
    }

    return subtree && below(watched, folder) && strcmp(folder, watched) != 0;
}

bool change_watch_folder_of(const char *path, char *out)
{
    size_t length = strlen(path);
    size_t cut = length;

    while (cut != 0 && path[cut - 1] != '\\') {
        cut--;
    }
    if (cut == 0 || cut == length) {
        return false;
    }

    /* "C:\NAME" is in "C:\"; "C:\A\NAME" in "C:\A". */
    size_t keep = cut == 3 && path[1] == ':' ? cut : cut - 1;

    memcpy(out, path, keep);
    out[keep] = '\0';

    return true;
}
