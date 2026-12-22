/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FAT_H_
#define _FAT_H_

#include <stdbool.h>
#include <stdint.h>

#include "ff.h"

/*
 * The FAT server's channels: its block driver's, the RAM disk's or the IDE
 * disk's, which its start list gives it (components/system/c_drive.system,
 * c_ide.system); the one it offers the kernel C: on, which the list leaves
 * unused; and the RAM disk's, which a list may give it beside a driver that
 * may have no disk, for C: to be served from that boot's own disk instead
 * (c_drive_ide.system, ADR-194).
 */
#define FAT_BLOCK_CHANNEL 0
#define FAT_KERNEL_CHANNEL 1
#define FAT_FALLBACK_CHANNEL 2

/**
 * @brief The Win32 error a request for a name meets when FatFs fails it
 */
uint32_t fat_name_error(FRESULT result);

/**
 * @brief Begin a line of the debug output with the drive's name, "C:" or the one its list gave
 */
void fat_say_drive(const char *after);

/**
 * @brief The volume while it is mounted, or NULL
 */
FATFS *fat_volume(void);

/**
 * @brief Close every open and every search, and unmount the volume if it is mounted
 */
void fat_unmount(void);

/**
 * @brief Whether this server has a disk: its own block channel's, or the RAM
 *        disk it falls back on. A disk it cannot use still counts.
 */
bool fat_disk_there(void);

#endif /* _FAT_H_ */
