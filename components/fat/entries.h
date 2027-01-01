/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENTRIES_H_
#define _ENTRIES_H_

#include <stdbool.h>

#include "ff.h"
#include "forever95/fs_protocol.h"
#include "names.h"

/*
 * What the FAT server does to directory entries by name (fs_protocol.h's
 * FS_OP_MAKE_DIRECTORY to FS_OP_SET_ATTRIBUTES), each with the errors
 * Windows 95 gave for it (Q55FILE, Q56DIR). The names are FatFs's already.
 */

void entries_make_directory(FsSlot *slot, const char *path);
void entries_remove_directory(FsSlot *slot, const char *path);
void entries_delete(FsSlot *slot, const char *path);
void entries_move(FsSlot *slot, const char *path, const char *to);

/**
 * @param folder_alone The name can only be a folder's, as one that ends in '\\'
 */
void entries_set_attributes(FsSlot *slot, const char *path, bool folder_alone);

/* A path and the name of a file beside it. */
#define ENTRIES_BESIDE_SIZE (2U * NAMES_UTF8_SIZE)

/**
 * @brief The path of a name in a path's folder that nothing has there, for a
 *        file that is on its way in or out
 */
FRESULT entries_name_aside(const char *path, char aside[ENTRIES_BESIDE_SIZE]);

#endif /* _ENTRIES_H_ */
