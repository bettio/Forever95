/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * STYLE EXCEPTION: FatFs's disk interface (diskio.h), with its names and
 * types.
 *
 * FatFs's one drive is its block driver's, the RAM disk's (ADR-180) or the
 * IDE disk's (ADR-194): every read and write is one protected call a window
 * of sectors, the sectors passing through the window both map. When the
 * start list gives the RAM disk as a fallback, and the first driver has no
 * disk, the drive is the RAM disk's from then on. When FatFs
 * syncs, as at every file's close, it asks the driver to put what was written
 * on the disk itself, which only a drive with a cache of its own has anything
 * to do for.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

#include "diskio.h"
#include "fat.h"
#include "forever95/block.h"
#include "microkit.h"

/* Where the start list maps the window. */
uintptr_t block_window;

static uint32_t disk_sectors;
static bool disk_ready;
static microkit_channel disk_channel = FAT_BLOCK_CHANNEL;

static uint32_t block_call(uint32_t label, uint32_t first, uint32_t count)
{
    microkit_mr_set(0, first);
    microkit_mr_set(1, count);

    return (uint32_t) microkit_msginfo_get_label(
        microkit_ppcall(disk_channel, microkit_msginfo_new(label, 2)));
}

/* The answer to BLOCK_INFO on @p channel, the disk's size kept when there is one. */
static uint32_t ask_size(microkit_channel channel)
{
    microkit_mr_set(0, 0);

    microkit_msginfo info = microkit_ppcall(channel, microkit_msginfo_new(BLOCK_INFO, 0));
    uint32_t label = (uint32_t) microkit_msginfo_get_label(info);

    /* FatFs is built here for 512-byte sectors alone: a drive of other blocks is refused. */
    if (label == BLOCK_OK && microkit_msginfo_get_count(info) >= 2 &&
        (uint32_t) microkit_mr_get(1) != BLOCK_SECTOR_SIZE) {
        return BLOCK_ERROR_REQUEST;
    }
    if (label == BLOCK_OK) {
        disk_sectors = (uint32_t) microkit_mr_get(0);
    }

    return label;
}

static DRESULT result_of(uint32_t label)
{
    switch (label) {
    case BLOCK_OK:
        return RES_OK;
    case BLOCK_ERROR_RANGE:
    case BLOCK_ERROR_REQUEST:
        return RES_PARERR;
    case BLOCK_ERROR_NO_DISK:
        return RES_NOTRDY;
    default:
        return RES_ERROR;
    }
}

bool fat_disk_there(void)
{
    if (ask_size(FAT_BLOCK_CHANNEL) != BLOCK_ERROR_NO_DISK) {
        return true;
    }

    return (microkit_pps & (1ULL << FAT_FALLBACK_CHANNEL)) != 0 &&
           ask_size(FAT_FALLBACK_CHANNEL) != BLOCK_ERROR_NO_DISK;
}

DSTATUS disk_initialize(BYTE pdrv)
{
    if (pdrv != 0) {
        return STA_NOINIT;
    }
    if (!disk_ready) {
        uint32_t label = ask_size(FAT_BLOCK_CHANNEL);

        if (label == BLOCK_ERROR_NO_DISK && (microkit_pps & (1ULL << FAT_FALLBACK_CHANNEL)) != 0) {
            label = ask_size(FAT_FALLBACK_CHANNEL);
            if (label == BLOCK_OK) {
                disk_channel = FAT_FALLBACK_CHANNEL;
                fat_say_drive(" is the RAM disk's, kept for this boot only\n");
            }
        }
        disk_ready = label == BLOCK_OK;
    }

    return disk_ready ? 0 : STA_NOINIT;
}

DSTATUS disk_status(BYTE pdrv)
{
    return pdrv == 0 && disk_ready ? 0 : STA_NOINIT;
}

DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || !disk_ready) {
        return RES_NOTRDY;
    }
    while (count != 0) {
        UINT part = count < BLOCK_WINDOW_SECTORS ? count : BLOCK_WINDOW_SECTORS;
        uint32_t label = block_call(BLOCK_READ, sector, part);

        if (label != BLOCK_OK) {
            return result_of(label);
        }
        memcpy(buff, (const void *) block_window, part * BLOCK_SECTOR_SIZE);
        buff += part * BLOCK_SECTOR_SIZE;
        sector += part;
        count -= part;
    }

    return RES_OK;
}

DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count)
{
    if (pdrv != 0 || !disk_ready) {
        return RES_NOTRDY;
    }
    while (count != 0) {
        UINT part = count < BLOCK_WINDOW_SECTORS ? count : BLOCK_WINDOW_SECTORS;

        memcpy((void *) block_window, buff, part * BLOCK_SECTOR_SIZE);

        uint32_t label = block_call(BLOCK_WRITE, sector, part);

        if (label != BLOCK_OK) {
            return result_of(label);
        }
        buff += part * BLOCK_SECTOR_SIZE;
        sector += part;
        count -= part;
    }

    return RES_OK;
}

DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff)
{
    if (pdrv != 0 || !disk_ready) {
        return RES_NOTRDY;
    }
    switch (cmd) {
    case CTRL_SYNC:
        return result_of(block_call(BLOCK_SYNC, 0, 0));
    case GET_SECTOR_COUNT:
        *(LBA_t *) buff = disk_sectors;
        return RES_OK;
    case GET_SECTOR_SIZE:
        *(WORD *) buff = BLOCK_SECTOR_SIZE;
        return RES_OK;
    case GET_BLOCK_SIZE:
        *(DWORD *) buff = 1;
        return RES_OK;
    default:
        return RES_PARERR;
    }
}
