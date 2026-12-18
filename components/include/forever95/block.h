/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_BLOCK_H_
#define _FOREVER95_BLOCK_H_

/*
 * The block calls a file system makes to its disk's driver (ADR-180): one
 * protected call a request, answered before the caller goes on, with the
 * blocks in a window of BLOCK_WINDOW_SIZE bytes that both map. The label
 * says what is asked; MR0 holds the first block and MR1 how many. The
 * answer's label is BLOCK_OK or why not; BLOCK_INFO's MR0 is the disk's
 * size in blocks and its MR1 a block's size in bytes: a disk's sector, or a
 * CD's 2048 bytes (ADR-465), and a CD drive's MR2 is 1 when its disc was
 * taken out or another put in since BLOCK_INFO was last asked, so that a
 * client asking at each request knows when to read the disc again.
 * BLOCK_SYNC asks that what was written be on the disk itself before the
 * answer, as an IDE drive's cache flush does (ADR-194). A driver of sDDF's
 * queues would serve the same requests through a queue instead.
 */

#define BLOCK_READ 1U
#define BLOCK_WRITE 2U
#define BLOCK_INFO 3U
#define BLOCK_SYNC 4U

#define BLOCK_OK 0U
/* Blocks that are not all on the disk. */
#define BLOCK_ERROR_RANGE 1U
/* No blocks, more than the window holds, or no such request. */
#define BLOCK_ERROR_REQUEST 2U
/* No memory left for the blocks written; none of them was. */
#define BLOCK_ERROR_FULL 3U
/* The driver has no drive to serve. */
#define BLOCK_ERROR_NO_DISK 4U
/* The disk would not do it, or did not answer in time. */
#define BLOCK_ERROR_IO 5U
/* The drive is there, but has no disc in it. */
#define BLOCK_ERROR_NO_MEDIUM 6U
/* A write, or a sync, to a drive that only reads. */
#define BLOCK_ERROR_READ_ONLY 7U
/*
 * The disc was taken out or another put in since BLOCK_INFO was last asked:
 * nothing is read until it is asked again.
 */
#define BLOCK_ERROR_CHANGED 8U

#define BLOCK_SECTOR_SIZE 512U
#define BLOCK_WINDOW_SIZE 0x10000U
#define BLOCK_WINDOW_SECTORS (BLOCK_WINDOW_SIZE / BLOCK_SECTOR_SIZE)

#endif /* _FOREVER95_BLOCK_H_ */
