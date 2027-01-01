/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILES_H_
#define _FILES_H_

#include <stdbool.h>

#include "ff.h"
#include "forever95/fs_protocol.h"

/*
 * The files the FAT server has open, and the opens of each (fs_protocol.h's
 * FS_OP_OPEN to FS_OP_FLUSH, FS_OP_INFORMATION, FS_OP_SET_TIMES, the locks
 * and FS_OP_COPY). Each answers in the slot it is given: its error, results
 * and data.
 */

/*
 * The most opens at once, and the most files: an open's index is the low
 * byte of its name. A program may keep its resource files open (a game held
 * 56 on one drive before its first cursor); Windows 95 refused none of
 * them (PROVISIONAL: its own limit is unmeasured).
 */
#define FILES_OPENS_MAX 256U
#define FILES_MAX 256U
/*
 * The most ranges locked at once, over every file: Windows 95 took the 300
 * Q75FIO2 asked of one file and refused none (PROVISIONAL past that).
 */
#define FILES_LOCKS_MAX 1024U

/**
 * @brief FS_OP_OPEN, the name already FatFs's
 */
void files_open(FsSlot *slot, const char *path);

/**
 * @brief Whether the file a name names, FatFs's spelling, is open
 */
bool files_is_open(const char *path);

/**
 * @brief Whether two names, FatFs's spelling, are one file's
 */
bool files_are_one(const char *path, const char *other);

/**
 * @brief All that a file is but its names, given to another one that is there
 *
 * That one keeps its entry and its place in the folder; what it was goes with
 * the first one's entry. Whatever ends it on its way leaves one of the two
 * under the name of the second, whole. When it fails the first one is still
 * there. Neither may be open.
 */
FRESULT files_give(const char *from, const char *to);

/**
 * @brief The path of an open file, by which it was opened first
 *
 * @param number Below FILES_MAX
 * @return NULL where no file is open
 */
const char *files_open_path(uint32_t number);

/**
 * @brief A folder that an open file's path leads through has another name now
 *
 * @param number As files_open_path's
 * @param way How much of the path led to the folder
 * @param to The folder's path from here on
 */
void files_folder_moved(uint32_t number, uint32_t way, const char *to);

void files_close(FsSlot *slot);

/**
 * @brief FS_OP_ACCESSED: the access dated as a close dates it, the open kept
 */
void files_accessed(FsSlot *slot);

/**
 * @brief Close every open and every file, writing what FatFs holds of each, for an unmount
 */
void files_close_all(void);

/**
 * @brief Write what FatFs holds of every open file, and with it of the volume
 *
 * @return false when any of it could not be written
 */
bool files_sync_all(void);

/**
 * @brief Drop the sector FatFs keeps of each open file, once files_sync_all wrote it
 */
void files_forget_sectors(void);

void files_read(FsSlot *slot);
void files_write(FsSlot *slot);
void files_size(FsSlot *slot);
void files_set_end(FsSlot *slot);
void files_flush(FsSlot *slot);
void files_information(FsSlot *slot);
void files_set_times(FsSlot *slot);
void files_lock(FsSlot *slot);
void files_unlock(FsSlot *slot);

/**
 * @brief FS_OP_COPY, both names already FatFs's
 */
void files_copy(FsSlot *slot, const char *from, const char *to);

#endif /* _FILES_H_ */
