/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The disk's sectors, read and written past FatFs (ADR-601). FatFs keeps a
 * sector of the FAT or of a directory in its window and one of each open
 * file in the file's own buffer: what it holds is written before any sector
 * is read or written here, and what a write replaced is dropped after, so
 * that the volume and its sectors never disagree.
 */

#include "sectors.h"

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "diskio.h"
#include "fat.h"
#include "files.h"
#include "forever95/block.h"
#include "partition.h"
#include "win32_errors.h"

/* FatFs's one drive, the sector no window holds, and a count FatFs makes again. */
#define DISK 0
#define NO_SECTOR ((LBA_t) 0 - 1)
#define COUNT_UNKNOWN 0xFFFFFFFFU

/* The disk looked for as a mount looks for it, and its size; false with the slot's error set. */
static bool disk_size(FsSlot *slot, uint32_t *sectors_out)
{
    LBA_t sectors = 0;

    if ((disk_initialize(DISK) & STA_NOINIT) != 0 ||
        disk_ioctl(DISK, GET_SECTOR_COUNT, &sectors) != RES_OK) {
        slot->error = ERROR_NOT_READY;
        return false;
    }
    *sectors_out = sectors;

    return true;
}

/* The disk's first sector, where its partition record is; NULL with the slot's error set. */
static const uint8_t *read_record(FsSlot *slot)
{
    static uint8_t record[BLOCK_SECTOR_SIZE];

    if (disk_read(DISK, record, 0, 1) != RES_OK) {
        slot->error = ERROR_READ_FAULT;
        return NULL;
    }

    return record;
}

/* The volume's place on the disk, all zeros for a disk with none; false when it cannot be read. */
static bool volume_place(FsSlot *slot, uint32_t disk_sectors, FatPartition *out)
{
    const FATFS *volume = fat_volume();
    const uint8_t *record = read_record(slot);

    out->first = 0;
    out->sectors = 0;
    out->type = 0;
    if (record == NULL) {
        return false;
    }
    if (volume != NULL) {
        (void) partition_at(record, volume->volbase, disk_sectors, out);
    } else {
        (void) partition_first_fat(record, disk_sectors, out);
    }

    return true;
}

void sectors_disk(FsSlot *slot)
{
    FatPartition place;
    uint32_t disk_sectors;

    if (!disk_size(slot, &disk_sectors) || !volume_place(slot, disk_sectors, &place)) {
        return;
    }
    slot->results[0] = disk_sectors;
    slot->results[1] = place.first;
    slot->results[2] = place.sectors;
    slot->results[3] = place.type;
    slot->results[4] = fat_volume() != NULL ? 1U : 0U;
}

/*
 * Sectors asked for by the disk's own numbers are those no partition has, of
 * whatever system, nor a volume that is the whole disk: what is in the volume
 * is asked for by the volume's numbers, and the rest is nobody's here.
 */
static bool outside_partitions(FsSlot *slot, uint32_t first, uint32_t count)
{
    const FATFS *volume = fat_volume();
    const uint8_t *record = read_record(slot);

    if (record == NULL) {
        return false;
    }
    if ((volume != NULL && volume->volbase == 0) ||
        (count != 0 && partition_overlaps(record, first, count))) {
        slot->error = ERROR_ACCESS_DENIED;
        return false;
    }

    return true;
}

/*
 * Where a request's sectors lie on the disk; false with the slot's error set
 * when those of the whole call are not all in the volume, or on the disk, so
 * that such a call moves none.
 */
static bool request_place(FsSlot *slot, uint32_t *first_out, uint32_t *count_out)
{
    uint32_t first = slot->arguments[1];
    uint32_t count = slot->arguments[2];
    uint32_t whole = slot->arguments[3] > count ? slot->arguments[3] : count;
    uint32_t disk_sectors;
    FatPartition place;

    if (count > FS_SECTORS_MAX) {
        slot->error = ERROR_INVALID_PARAMETER;
        return false;
    }
    if (!disk_size(slot, &disk_sectors)) {
        return false;
    }
    if (slot->arguments[0] == FS_SECTORS_DISK) {
        place.first = 0;
        place.sectors = disk_sectors;
    } else if (!volume_place(slot, disk_sectors, &place)) {
        return false;
    }
    if (first > place.sectors || whole > place.sectors - first) {
        slot->error = ERROR_SECTOR_NOT_FOUND;
        return false;
    }
    if (slot->arguments[0] == FS_SECTORS_DISK && !outside_partitions(slot, first, whole)) {
        return false;
    }
    *first_out = place.first + first;
    *count_out = count;

    return true;
}

void sectors_read(FsSlot *slot)
{
    uint32_t first;
    uint32_t count;

    if (!request_place(slot, &first, &count)) {
        return;
    }
    if (!files_sync_all()) {
        slot->error = ERROR_WRITE_FAULT;
        return;
    }
    if (count != 0 && disk_read(DISK, slot->data, first, count) != RES_OK) {
        slot->error = ERROR_READ_FAULT;
        return;
    }
    slot->data_length = count * BLOCK_SECTOR_SIZE;
}

void sectors_write(FsSlot *slot)
{
    uint32_t first;
    uint32_t count;
    FATFS *volume = fat_volume();

    if (!request_place(slot, &first, &count)) {
        return;
    }
    if (slot->data_length != count * BLOCK_SECTOR_SIZE) {
        slot->error = ERROR_INVALID_PARAMETER;
        return;
    }
    if (!files_sync_all() || (count != 0 && (disk_write(DISK, slot->data, first, count) != RES_OK ||
                                             disk_ioctl(DISK, CTRL_SYNC, NULL) != RES_OK))) {
        slot->error = ERROR_WRITE_FAULT;
        return;
    }
    if (volume != NULL) {
        volume->winsect = NO_SECTOR;
        volume->wflag = 0;
        /* The free clusters are counted again: the FAT may be other than it was. */
        volume->free_clst = COUNT_UNKNOWN;
        volume->last_clst = COUNT_UNKNOWN;
        files_forget_sectors();
    }
    if (slot->arguments[0] == FS_SECTORS_DISK && first == 0) {
        /* A new partition record: the volume mounted by the old one is no more. */
        fat_unmount();
    }
}
