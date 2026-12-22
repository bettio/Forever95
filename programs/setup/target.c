/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "target.h"

/* 512 MB, the size below which Microsoft gives a volume no FAT32. */
#define FAT32_LEAST (512U * 2048U)

setup_target_t setup_target_judge(const SetupTargetFacts *facts)
{
    SetupMbrPartition partition;

    if (facts->sectors == 0) {
        return SetupTargetNone;
    }
    /* A volume from the disk's first sector has its boot code where a partition table would be. */
    if (facts->mounted && facts->volume_first == 0) {
        return SetupTargetOther;
    }
    switch (setup_mbr_read(facts->record, &partition)) {
    case SetupMbrEmpty:
        return facts->sectors < SETUP_TARGET_LEAST ? SetupTargetSmall : SetupTargetEmpty;
    case SetupMbrOneFat:
        break;
    default:
        return SetupTargetOther;
    }
    if (!facts->mounted || facts->fat12) {
        return SetupTargetUnread;
    }

    return facts->system ? SetupTargetSystem : SetupTargetVolume;
}

bool setup_target_usable(setup_target_t target)
{
    return target == SetupTargetEmpty || target == SetupTargetVolume;
}

uint8_t setup_target_type(uint32_t sectors)
{
    return sectors - SETUP_MBR_FIRST < FAT32_LEAST ? SETUP_MBR_FAT16_LBA : SETUP_MBR_FAT32_LBA;
}
