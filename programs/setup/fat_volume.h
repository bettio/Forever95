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
 * The first sectors of the volume Setup puts FreeDOS on (ADR-603). A new one
 * is made as DOS's FORMAT makes it, from the parameters INT 21h's 440Dh gives
 * for its partition (function 60h, the FAT32 category): the FATs and the root
 * folder cleared, then each FAT's first sector, FAT32's count of free
 * clusters, and the boot sector last, so that an ended Setup leaves no
 * volume. The boot sector is FreeDOS's, filled in as its SYS fills it in: the
 * volume's own parameters over its code's, its name for the maker, the drive
 * the BIOS starts from. No Windows call, so the host tests hold it.
 */

#ifndef _FAT_VOLUME_H_
#define _FAT_VOLUME_H_

#include <stdbool.h>
#include <stdint.h>

#define SETUP_VOLUME_SECTOR 512U
/* The parameters 440Dh's 60h gives, FAT32's included. */
#define SETUP_VOLUME_PARAMETERS 60U
/* Where FAT32 keeps its count of free clusters, and the copy of the boot sector. */
#define SETUP_VOLUME_INFO 1U
#define SETUP_VOLUME_BACKUP 6U

typedef struct SetupVolume
{
    bool fat32;
    uint32_t sectors;
    uint32_t cluster_sectors;
    /* The sectors before the first FAT, and each FAT's. */
    uint32_t reserved;
    uint32_t fat_sectors;
    uint32_t clusters;
    /* From the first sector on, how many a new volume has cleared. */
    uint32_t cleared;
} SetupVolume;

/**
 * @brief The volume @p parameters describe, 440Dh's 60h of 60 bytes; false
 *        for one Setup cannot make: not 512 bytes a sector, not two FATs, or
 *        clusters that are not the FAT's kind
 */
bool setup_volume_read(const uint8_t *parameters, SetupVolume *volume);

/**
 * @brief The boot sector of a new volume into @p sector: @p code, FreeDOS's
 *        for the volume's FAT, over @p parameters, with @p serial
 */
void setup_volume_boot(const uint8_t *parameters, const uint8_t *code, uint32_t serial,
                       uint8_t *sector);

/**
 * @brief FreeDOS's boot sector for a volume that has its files already, into
 *        @p sector: @p code over the parameters of @p old, its boot sector;
 *        false when @p old is no boot sector of the FAT @p code is for
 */
bool setup_volume_boot_over(const uint8_t *old, const uint8_t *code, bool fat32, uint8_t *sector);

/**
 * @brief Each FAT's first sector on a new volume
 */
void setup_volume_fat(const SetupVolume *volume, uint8_t *sector);

/**
 * @brief FAT32's sector of free clusters on a new volume
 */
void setup_volume_info(const SetupVolume *volume, uint8_t *sector);

#endif
