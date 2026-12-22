/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "volume_lock.h"

/* Level 0 and its formatting lock. */
#define EXCLUSIVE_MAX 2U
#define LEVEL_MAX 3U
/* The permissions level 1 keeps: with the formatting bit it is granted, and the bit forgotten. */
#define LEVEL_PERMISSIONS (VOLUME_LOCK_WRITES | VOLUME_LOCK_NO_MAPS)

/*
 * Q111VW2W levels, jump, same, mixed and permissions: 1, 2 and 3 in that
 * order alone; level 0 beside neither; and level 0 again only to format.
 * Level 0 wants no open file (Q111LOCK held_self, held_kid).
 */
bool volume_lock_take(VolumeLock *lock, uint32_t program, uint32_t level, uint32_t permissions,
                      bool files_open)
{
    if (lock->program == 0) {
        if (level > 1 || (level == 0 && (files_open || permissions == VOLUME_LOCK_FORMATTING))) {
            return false;
        }
        lock->program = program;
        lock->held = 1;
        lock->exclusive = level == 0;
        lock->permissions = level == 0 ? 0 : permissions & LEVEL_PERMISSIONS;
        lock->changed = 0;

        return true;
    }
    if (lock->program != program) {
        return false;
    }
    if (lock->exclusive) {
        if (level != 0 || permissions != VOLUME_LOCK_FORMATTING || lock->held == EXCLUSIVE_MAX) {
            return false;
        }
    } else if (level != lock->held + 1 || level > LEVEL_MAX) {
        return false;
    }
    lock->held++;

    return true;
}

bool volume_lock_give(VolumeLock *lock, uint32_t program)
{
    if (lock->program == 0 || lock->program != program) {
        return false;
    }
    lock->held--;
    if (lock->held == 0) {
        lock->program = 0;
        lock->exclusive = false;
        lock->permissions = 0;
        lock->changed = 0;
    }

    return true;
}

uint32_t volume_lock_level(const VolumeLock *lock)
{
    if (lock->program == 0) {
        return VOLUME_LOCK_NO_LEVEL;
    }

    return lock->exclusive ? 0 : lock->held;
}

bool volume_lock_formatting(const VolumeLock *lock)
{
    return lock->exclusive && lock->held == EXCLUSIVE_MAX;
}

uint32_t volume_lock_permissions(const VolumeLock *lock)
{
    return volume_lock_formatting(lock) ? VOLUME_LOCK_FORMATTING : lock->permissions;
}

bool volume_lock_flag(VolumeLock *lock, uint32_t program, uint32_t *changed_out)
{
    if (lock->program == 0 || lock->program != program) {
        return false;
    }
    *changed_out = lock->changed;
    lock->changed = 0;

    return true;
}

static volume_lock_verdict_t judge_exclusive(const VolumeLock *lock, bool owner,
                                             volume_lock_use_t use)
{
    if (!owner) {
        /* A raw write answers as one with no lock does, whoever holds the volume (PROVISIONAL). */
        return use == VolumeLockUseRawWrite ? VolumeLockRefusesWrite : VolumeLockRefusesAll;
    }
    if (use == VolumeLockUseRawRead || use == VolumeLockUseRawWrite ||
        !volume_lock_formatting(lock)) {
        return VolumeLockAllows;
    }

    return VolumeLockRefusesFormatting;
}

/*
 * Q111LOCK at_level and Q111LV1: at level 1 the permissions decide, a mapping
 * refused even to the lock's owner. Microsoft's table for the levels above:
 * what the permissions refuse stays refused, what they allow others waits, a
 * write from level 2 and a read or a mapping at level 3 (PROVISIONAL: on
 * Windows 95 the whole child of Q111LV2 stood still, at both).
 */
static volume_lock_verdict_t judge_levels(const VolumeLock *lock, bool owner, volume_lock_use_t use)
{
    if (use == VolumeLockUseMap && (lock->permissions & VOLUME_LOCK_NO_MAPS) != 0) {
        return VolumeLockRefusesMap;
    }
    if (owner) {
        return VolumeLockAllows;
    }

    switch (use) {
    case VolumeLockUseRawWrite:
        return VolumeLockRefusesWrite;
    case VolumeLockUseWrite:
        if ((lock->permissions & VOLUME_LOCK_WRITES) == 0) {
            return VolumeLockRefusesWrite;
        }
        return lock->held >= 2 ? VolumeLockHolds : VolumeLockAllows;
    case VolumeLockUseRead:
    case VolumeLockUseMap:
    case VolumeLockUseRawRead:
    default:
        return lock->held >= LEVEL_MAX ? VolumeLockHolds : VolumeLockAllows;
    }
}

/* With no lock everything is allowed but a raw write, which needs one (Q111NOLK). */
volume_lock_verdict_t volume_lock_judge(const VolumeLock *lock, uint32_t program,
                                        volume_lock_use_t use)
{
    if (lock->program == 0) {
        return use == VolumeLockUseRawWrite ? VolumeLockRefusesWrite : VolumeLockAllows;
    }

    return lock->exclusive ? judge_exclusive(lock, lock->program == program, use)
                           : judge_levels(lock, lock->program == program, use);
}

/* Q111LOCK lockflag: the owner's own writes are no change (PROVISIONAL: nor its mappings). */
void volume_lock_used(VolumeLock *lock, uint32_t program, volume_lock_use_t use)
{
    if (lock->program == 0 || lock->program == program) {
        return;
    }
    if (use == VolumeLockUseWrite) {
        lock->changed |= VOLUME_LOCK_WRITTEN;
    } else if (use == VolumeLockUseMap) {
        lock->changed |= VOLUME_LOCK_MAPPED;
    }
}
