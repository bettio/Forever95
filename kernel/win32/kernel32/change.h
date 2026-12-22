/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _KERNEL32_CHANGE_H_
#define _KERNEL32_CHANGE_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "file_object.h"
#include "file_path.h"

/*
 * Change notifications (ADR-224): what the file calls tell the watches
 * FindFirstChangeNotificationA made. Every hook costs nothing while no
 * watch lives.
 */

/* FILE_NOTIFY_CHANGE_ bits. */
#define CHANGE_FILE_NAME 0x01U
#define CHANGE_DIR_NAME 0x02U
#define CHANGE_ATTRIBUTES 0x04U
#define CHANGE_SIZE 0x08U
#define CHANGE_LAST_WRITE 0x10U

/* Where a change is: the folder it is in and the entry itself, long and in capitals. */
typedef struct
{
    bool known;
    char folder[FILE_PATH_MAX];
    char item[FILE_PATH_MAX];
} ChangePlace;

/**
 * @brief Whether any watch lives, so that a change is worth placing
 */
bool kernel32_changes_watched(void);

/**
 * @brief Whether any program watches a folder of the drive, which a level 0 lock refuses (ADR-602)
 *
 * @param letter 'A' to 'Z'
 */
bool kernel32_drive_watched(uint32_t letter);

/**
 * @brief Place a full path, before what changes it: its folder must be there
 */
void kernel32_change_place(const char *full, ChangePlace *out);

/**
 * @brief Tell every watch a change reaches, which then signals
 */
void kernel32_change_signal(const ChangePlace *place, uint32_t kinds);

/**
 * @brief Remember a file opened to write, whose writes signal at its close
 */
void kernel32_change_track(const FileObject *file, const char *full);

/**
 * @brief Mark what a file's write, new end or new times will signal at its close
 */
void kernel32_change_mark(const FileObject *file, uint32_t kinds);

/**
 * @brief A handle to a file closed: signal what it was marked with
 */
void kernel32_change_closed(const FileObject *file);

#ifdef __cplusplus
}
#endif

#endif /* _KERNEL32_CHANGE_H_ */
