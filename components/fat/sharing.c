/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "sharing.h"

#include <stddef.h>

#include "forever95/fs_protocol.h"

/* Windows 95 counts an open asking for no access as a reader (Q55FILE share, noaccess). */
static uint32_t counted_access(uint32_t access)
{
    return access == 0 ? FS_ACCESS_READ : access;
}

bool sharing_allows(uint32_t access, uint32_t share, uint32_t other_access, uint32_t other_share)
{
    uint32_t mine = counted_access(access);
    uint32_t theirs = counted_access(other_access);

    return ((mine & FS_ACCESS_READ) == 0 || (other_share & FS_SHARE_READ) != 0) &&
           ((mine & FS_ACCESS_WRITE) == 0 || (other_share & FS_SHARE_WRITE) != 0) &&
           ((theirs & FS_ACCESS_READ) == 0 || (share & FS_SHARE_READ) != 0) &&
           ((theirs & FS_ACCESS_WRITE) == 0 || (share & FS_SHARE_WRITE) != 0);
}

/*
 * Whether two ranges share a byte. A range of nothing shares none: Q55FILE
 * lock_zero locked one where no lock stood, so one inside a locked range, or a
 * read of no bytes there, is PROVISIONAL.
 */
static bool ranges_meet(uint32_t first, uint32_t first_length, uint32_t second,
                        uint32_t second_length)
{
    if (first_length == 0 || second_length == 0) {
        return false;
    }

    return first >= second ? first - second < second_length : second - first < first_length;
}

/*
 * Q55FILE lock: a range that meets any range of the file already locked, by
 * this open or another, is refused (lock_same, lock_overlap, lock2_inside);
 * one beside it, past the end, or of no bytes is had (lock2_next, lock_past,
 * lock_zero).
 */
bool sharing_lock(const SharingLocks *table, const void *open, const void *file, uint32_t offset,
                  uint32_t length)
{
    SharingLock *free_lock = NULL;

    for (uint32_t i = 0; i < table->count; i++) {
        SharingLock *lock = &table->locks[i];

        if (lock->owner == NULL) {
            free_lock = free_lock != NULL ? free_lock : lock;
        } else if (lock->file == file && ranges_meet(offset, length, lock->offset, lock->length)) {
            return false;
        }
    }
    /* PROVISIONAL: what Windows 95 answers with every lock taken. */
    if (free_lock == NULL) {
        return false;
    }
    free_lock->owner = open;
    free_lock->file = file;
    free_lock->offset = offset;
    free_lock->length = length;

    return true;
}

/*
 * Q55FILE unlock: only the very range an open locked, by that open; anything
 * else is refused (unlock_none, unlock_part, unlock_by_h2, unlock_again).
 */
bool sharing_unlock(const SharingLocks *table, const void *open, uint32_t offset, uint32_t length)
{
    for (uint32_t i = 0; i < table->count; i++) {
        SharingLock *lock = &table->locks[i];

        if (lock->owner == open && lock->offset == offset && lock->length == length) {
            lock->owner = NULL;
            return true;
        }
    }

    return false;
}

/* Q55FILE lock_kept: a close undoes every lock its open had. */
void sharing_unlock_all(const SharingLocks *table, const void *open)
{
    for (uint32_t i = 0; i < table->count; i++) {
        if (table->locks[i].owner == open) {
            table->locks[i].owner = NULL;
        }
    }
}

/* Q55FILE h2_locked, h2_span: a read or a write that takes in one locked byte is refused whole. */
bool sharing_locked_by_other(const SharingLocks *table, const void *open, const void *file,
                             uint32_t offset, uint32_t length)
{
    for (uint32_t i = 0; i < table->count; i++) {
        const SharingLock *lock = &table->locks[i];

        if (lock->owner != NULL && lock->owner != open && lock->file == file &&
            ranges_meet(offset, length, lock->offset, lock->length)) {
            return true;
        }
    }

    return false;
}
