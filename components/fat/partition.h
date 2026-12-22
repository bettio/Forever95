/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PARTITION_H_
#define _PARTITION_H_

#include <stdbool.h>
#include <stdint.h>

/*
 * Where a disk's volume is, from the partition record in its first sector.
 * FatFs finds a volume by its boot sector, so it finds none in a partition
 * that is not formatted yet; whoever formats it asks for its sectors all the
 * same (ADR-601). Pure, so that the host tests hold it.
 */

typedef struct
{
    uint32_t first;
    uint32_t sectors;
    /* The record's type byte; 0 for a disk that is all one volume, with no record. */
    uint8_t type;
} FatPartition;

/**
 * @brief The partition of a mounted volume: the entry that starts at its
 *        first sector, or the whole disk for a volume that starts at sector 0
 *
 * @param record The disk's first sector
 * @param first The volume's first sector, as FatFs mounted it
 * @param disk_sectors The disk's size
 * @return false when no entry starts there, or the one that does runs past the disk
 */
bool partition_at(const uint8_t *record, uint32_t first, uint32_t disk_sectors, FatPartition *out);

/**
 * @brief The first partition of a FAT type, for a disk with no volume mounted
 *
 * @return false for a disk with no partition record, no FAT partition in it,
 *         or one that runs past the disk
 */
bool partition_first_fat(const uint8_t *record, uint32_t disk_sectors, FatPartition *out);

/**
 * @brief Whether any of a stretch of the disk's sectors lies in a partition,
 *        of whatever type
 *
 * @param count At least 1
 * @return false for a disk with no partition record
 */
bool partition_overlaps(const uint8_t *record, uint32_t first, uint32_t count);

#endif /* _PARTITION_H_ */
