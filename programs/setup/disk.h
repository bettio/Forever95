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
 * The PC's first hard disk, drive C:, as Setup prepares it when it starts
 * from its own CD (ADR-603): looked at, made one volume when it is empty,
 * and given FreeDOS's boot code. A volume's sectors go through VWIN32, as a
 * DOS formatter's do on Windows 95, and the partition record, which VWIN32
 * does not reach, through Forever95's own call for it (ADR-602).
 */

#ifndef _DISK_H_
#define _DISK_H_

#include "win32.h"

#include "target.h"

/* FreeDOS's boot code as the CD carries it (tools/freedos_set.py): a sector of each. */
#define SETUP_BOOT_RECORD 0U
#define SETUP_BOOT_FAT16 1U
#define SETUP_BOOT_FAT32 2U
#define SETUP_BOOT_SIZE (3U * SETUP_MBR_SECTOR)

/* What setup_disk_make tells of, whatever the disk's size. */
#define SETUP_DISK_STEPS 16U

typedef struct SetupDisk
{
    setup_target_t target;
    DWORD sectors;
    DWORD heads;
    DWORD track_sectors;
    BOOL fat32;
    /* The room on its volume, or about what a new one will have, and how it is given out. */
    DWORD free_kb;
    DWORD cluster_bytes;
    /* The system's file that keeps Setup off it, or NULL. */
    const char *system;
    BYTE record[SETUP_MBR_SECTOR];
} SetupDisk;

/* Told of each of setup_disk_make's steps as it begins. */
typedef void (*setup_disk_tell_t)(void *context);

/**
 * @brief Look at the disk; nothing on it changes
 */
void setup_disk_look(SetupDisk *disk);

/**
 * @brief Make an empty disk one volume, FreeDOS's boot code in its record and
 *        in the volume, and drive C: of it
 */
BOOL setup_disk_make(SetupDisk *disk, const BYTE *boot, setup_disk_tell_t tell, void *context);

/**
 * @brief Put FreeDOS's boot code on a disk that has its volume, the sectors
 *        it replaces kept in @p aside first, a folder that is there
 */
BOOL setup_disk_start(SetupDisk *disk, const BYTE *boot, const char *aside);

#endif
