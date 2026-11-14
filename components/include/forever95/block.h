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
 * sectors in a window of BLOCK_WINDOW_SIZE bytes that both map. The label
 * says what is asked; MR0 holds the first sector and MR1 how many. The
 * answer's label is BLOCK_OK or why not; BLOCK_INFO's MR0 is the disk's
 * size in sectors. BLOCK_SYNC asks that what was written be on the disk
 * itself before the answer, as an IDE drive's cache flush does (ADR-194). A
 * driver of sDDF's queues would serve the same requests through a queue
 * instead.
 */

#define BLOCK_READ 1U
#define BLOCK_WRITE 2U
#define BLOCK_INFO 3U
#define BLOCK_SYNC 4U

#define BLOCK_OK 0U
/* Sectors that are not all on the disk. */
#define BLOCK_ERROR_RANGE 1U
/* No sectors, more than the window holds, or no such request. */
#define BLOCK_ERROR_REQUEST 2U
/* No memory left for the sectors written; none of them was. */
#define BLOCK_ERROR_FULL 3U
/* The driver has no disk to serve. */
#define BLOCK_ERROR_NO_DISK 4U
/* The disk would not do it, or did not answer in time. */
#define BLOCK_ERROR_IO 5U

#define BLOCK_SECTOR_SIZE 512U
#define BLOCK_WINDOW_SIZE 0x10000U
#define BLOCK_WINDOW_SECTORS (BLOCK_WINDOW_SIZE / BLOCK_SECTOR_SIZE)

#endif /* _FOREVER95_BLOCK_H_ */
