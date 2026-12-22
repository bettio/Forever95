/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SHARING_H_
#define _SHARING_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * What the opens of one file allow each other, as Windows 95 had it (Q55FILE
 * share and lock), for the server of any drive: which opens may stand beside
 * each other, and the ranges of a file its opens have locked. An access and a
 * sharing are the protocol's bits (FS_ACCESS_*, FS_SHARE_*).
 *
 * Pure, so the host holds it to the trace itself (host.sharing). An open and
 * a file are told from others by their addresses, which are never followed.
 */

/**
 * @brief Whether an open of one access and sharing may stand beside another
 *        open of the same file
 */
bool sharing_allows(uint32_t access, uint32_t share, uint32_t other_access, uint32_t other_share);

/*
 * A range of a file one open has locked (Q55FILE lock): it alone may read and
 * write those bytes until it unlocks them or closes. One with no owner is free.
 */
typedef struct
{
    const void *owner;
    const void *file;
    uint32_t offset;
    uint32_t length;
} SharingLock;

/* A server's ranges, over every file; the table is its own, zeroed before the first call. */
typedef struct
{
    SharingLock *locks;
    uint32_t count;
} SharingLocks;

/**
 * @brief Lock a range of an open's file
 *
 * @return false when it meets a range of that file already locked, by this
 *         open or another, or when the table is full
 */
bool sharing_lock(const SharingLocks *table, const void *open, const void *file, uint32_t offset,
                  uint32_t length);

/**
 * @brief Unlock a range
 *
 * @return false when it is not the very range this open locked
 */
bool sharing_unlock(const SharingLocks *table, const void *open, uint32_t offset, uint32_t length);

/**
 * @brief Undo every lock an open has, as its close does
 */
void sharing_unlock_all(const SharingLocks *table, const void *open);

/**
 * @brief Whether bytes of an open's file are locked by any other open of it
 */
bool sharing_locked_by_other(const SharingLocks *table, const void *open, const void *file,
                             uint32_t offset, uint32_t length);

#endif /* _SHARING_H_ */
