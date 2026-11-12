/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SEARCH_H_
#define _SEARCH_H_

#include "ff.h"
#include "forever95/fs_protocol.h"

/*
 * The FAT server's searches (fs_protocol.h's FS_OP_FIND_FIRST to
 * FS_OP_FIND_CLOSE): a directory read in its order, each entry held to the
 * pattern by Windows 95's wildcards (match.h).
 */

/* The searches open at once. */
#define SEARCHES_MAX 32U

/**
 * @brief FS_OP_FIND_FIRST, the request's name as the kernel sent it, in ANSI
 */
void search_first(FsSlot *slot);

void search_next(FsSlot *slot);
void search_close(FsSlot *slot);

/**
 * @brief Close every search, for an unmount
 */
void search_close_all(void);

/**
 * @brief A directory was removed: every search of it is over, whatever it had
 *        still to find (Q69NAME: "." found before RemoveDirectoryA, nothing after)
 *
 * @param cluster The directory's first cluster
 */
void search_directory_gone(DWORD cluster);

#endif /* _SEARCH_H_ */
