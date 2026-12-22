/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SECTORS_H_
#define _SECTORS_H_

#include "forever95/fs_protocol.h"

/*
 * The disk beneath the volume (fs_protocol.h's FS_OP_DISK, FS_OP_READ_SECTORS
 * and FS_OP_WRITE_SECTORS; ADR-601): its size, its partition, and its sectors,
 * for the programs that read and format disks. Each answers in the slot it is
 * given, whether the volume is mounted or not, since a partition that is not
 * formatted yet cannot be.
 */

void sectors_disk(FsSlot *slot);
void sectors_read(FsSlot *slot);
void sectors_write(FsSlot *slot);

#endif /* _SECTORS_H_ */
