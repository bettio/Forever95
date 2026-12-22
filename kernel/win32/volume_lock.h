/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _VOLUME_LOCK_H_
#define _VOLUME_LOCK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * A volume's lock as Windows 95 gives it to a disk's tools (ADR-602): one
 * program's, either level 0, with the formatting lock over it, or levels 1, 2
 * and 3, each over the one before. Pure: who may lock, what a lock leaves the
 * others, and nothing of the volume. Measured by Q111VW2W, Q111LOCK and
 * Q111LV0 to Q111LV4; what those could not show, levels 2 and 3 against
 * another program's calls, is Microsoft's own table (INT 21h 440Dh, 70h).
 */

/* The level of a volume that is not locked. */
#define VOLUME_LOCK_NO_LEVEL 0xFFFFU

/* A lock's permissions: others may write, no file may be mapped, and level 0's formatting. */
#define VOLUME_LOCK_WRITES 0x0001U
#define VOLUME_LOCK_NO_MAPS 0x0002U
#define VOLUME_LOCK_FORMATTING 0x0004U

/* What the lock's flag tells its owner: another program wrote, or mapped a file. */
#define VOLUME_LOCK_WRITTEN 0x0001U
#define VOLUME_LOCK_MAPPED 0x0002U

typedef struct
{
    /* The program holding it, a process ID; 0 while there is no lock. */
    uint32_t program;
    /* How many it holds: 2 with the formatting lock, or as many as its level. */
    uint32_t held;
    /* Whether it is level 0's. */
    bool exclusive;
    /* Level 1's permissions, which stay for the levels above it. */
    uint32_t permissions;
    /* What the flag will tell next. */
    uint32_t changed;
} VolumeLock;

/* What a program wants of a locked volume. */
typedef enum
{
    VolumeLockUseRead,
    VolumeLockUseWrite,
    VolumeLockUseMap,
    /* Its sectors, past its files. */
    VolumeLockUseRawRead,
    VolumeLockUseRawWrite
} volume_lock_use_t;

typedef enum
{
    VolumeLockAllows,
    /* The call waits until the lock comes down to a level that allows it. */
    VolumeLockHolds,
    /* Refused with level 0's error, the formatting lock's, or a disk's written to in vain. */
    VolumeLockRefusesAll,
    VolumeLockRefusesFormatting,
    VolumeLockRefusesWrite,
    /* A mapping, which has an error of its own. */
    VolumeLockRefusesMap
} volume_lock_verdict_t;

/**
 * @brief A lock asked for
 *
 * @param program The program asking, a process ID
 * @param level 0 to 3
 * @param permissions VOLUME_LOCK_*, read for level 1 and for level 0's second lock alone
 * @param files_open Whether any file of the volume is open, whoever opened it
 * @return false when it is refused, with nothing changed
 */
bool volume_lock_take(VolumeLock *lock, uint32_t program, uint32_t level, uint32_t permissions,
                      bool files_open);

/**
 * @brief A program gives its last lock back
 *
 * @return false when it holds none
 */
bool volume_lock_give(VolumeLock *lock, uint32_t program);

/**
 * @brief The level, or VOLUME_LOCK_NO_LEVEL
 */
uint32_t volume_lock_level(const VolumeLock *lock);

/**
 * @brief The permissions as any program is told them, beside the level
 */
uint32_t volume_lock_permissions(const VolumeLock *lock);

/**
 * @brief Whether the volume is locked for formatting, and no file of it can be reached
 */
bool volume_lock_formatting(const VolumeLock *lock);

/**
 * @brief The lock's flag, which being asked forgets
 *
 * @param[out] changed_out VOLUME_LOCK_WRITTEN and VOLUME_LOCK_MAPPED
 * @return false for a program that does not hold the lock
 */
bool volume_lock_flag(VolumeLock *lock, uint32_t program, uint32_t *changed_out);

/**
 * @brief Whether a program may use the volume so now
 */
volume_lock_verdict_t volume_lock_judge(const VolumeLock *lock, uint32_t program,
                                        volume_lock_use_t use);

/**
 * @brief A use that was allowed is made, for the lock's flag
 */
void volume_lock_used(VolumeLock *lock, uint32_t program, volume_lock_use_t use);

#ifdef __cplusplus
}
#endif

#endif /* _VOLUME_LOCK_H_ */
