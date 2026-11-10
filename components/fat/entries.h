/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ENTRIES_H_
#define _ENTRIES_H_

#include "forever95/fs_protocol.h"

/*
 * What the FAT server does to directory entries by name (fs_protocol.h's
 * FS_OP_MAKE_DIRECTORY to FS_OP_SET_ATTRIBUTES), each with the errors
 * Windows 95 gave for it (Q55FILE, Q56DIR). The names are FatFs's already.
 */

void entries_make_directory(FsSlot *slot, const char *path);
void entries_remove_directory(FsSlot *slot, const char *path);
void entries_delete(FsSlot *slot, const char *path);
void entries_move(FsSlot *slot, const char *path, const char *to);
void entries_set_attributes(FsSlot *slot, const char *path);

#endif /* _ENTRIES_H_ */
