/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FILES_H_
#define _FILES_H_

#include <stdbool.h>

#include "forever95/fs_protocol.h"

/*
 * The files the FAT server has open, and the opens of each (fs_protocol.h's
 * FS_OP_OPEN to FS_OP_FLUSH, FS_OP_INFORMATION and FS_OP_SET_TIMES). Each
 * answers in the slot it is given: its error, results and data.
 */

/* The most opens at once: one for each of the kernel's file objects. */
#define FILES_OPENS_MAX 128U
/* The most files open at once. */
#define FILES_MAX 64U

/**
 * @brief FS_OP_OPEN, the name already FatFs's
 */
void files_open(FsSlot *slot, const char *path);

/**
 * @brief Whether the file a name names, FatFs's spelling, is open
 */
bool files_is_open(const char *path);

void files_close(FsSlot *slot);
void files_read(FsSlot *slot);
void files_write(FsSlot *slot);
void files_size(FsSlot *slot);
void files_set_end(FsSlot *slot);
void files_flush(FsSlot *slot);
void files_information(FsSlot *slot);
void files_set_times(FsSlot *slot);

#endif /* _FILES_H_ */
