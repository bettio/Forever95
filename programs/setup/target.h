/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

/*
 * What Setup may do with the PC's first hard disk when it starts from its
 * own CD (ADR-603). An empty disk becomes one volume. A disk with one FAT
 * volume and no system on it keeps its files, and gets a system beside them.
 * Any other disk is left as it is. No Windows call, so the host tests hold
 * it.
 */

#ifndef _TARGET_H_
#define _TARGET_H_

#include <stdbool.h>
#include <stdint.h>

#include "mbr.h"

/* The least an empty disk may have: 32 MB, room for FreeDOS and Forever95 with none of the rest. */
#define SETUP_TARGET_LEAST (32U * 2048U)

typedef enum
{
    /* No partition on it: one is made of the whole disk. */
    SetupTargetEmpty,
    /* One FAT volume and no system: its files stay. */
    SetupTargetVolume,
    /* From here on Setup leaves the disk alone. No disk answers. */
    SetupTargetNone,
    SetupTargetSmall,
    /* A system starts from its volume. */
    SetupTargetSystem,
    /* Several partitions, one that is not a FAT one, or a volume with no partition. */
    SetupTargetOther,
    /* One FAT partition with nothing on it that Forever95 can read, or a FAT12 one. */
    SetupTargetUnread
} setup_target_t;

typedef struct SetupTargetFacts
{
    /* The disk's size; 0 when no driver answers for it. */
    uint32_t sectors;
    /* Its first sector. */
    const uint8_t *record;
    /* Whether its volume is mounted, and where that starts: 0 on a disk with no partition. */
    bool mounted;
    uint32_t volume_first;
    bool fat12;
    /* Whether a system's files are in the volume's root folder. */
    bool system;
} SetupTargetFacts;

/**
 * @brief What Setup may do with a disk
 */
setup_target_t setup_target_judge(const SetupTargetFacts *facts);

/**
 * @brief Whether Setup goes on with a disk judged @p target
 */
bool setup_target_usable(setup_target_t target);

/**
 * @brief The type of the partition Setup makes on an empty disk of
 *        @p sectors: FAT32 from 512 MB on, as Windows 95's FDISK offers it
 */
uint8_t setup_target_type(uint32_t sectors);

#endif
