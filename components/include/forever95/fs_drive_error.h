/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_FS_DRIVE_ERROR_H_
#define _FOREVER95_FS_DRIVE_ERROR_H_

/*
 * How a drive refuses every request alike, for one reason: a CD-ROM drive
 * with no disc in it (Q77DRV nomedia), a volume with no file system or locked
 * for formatting (Q111FMT), one another program has locked (Q111LV0). The
 * reason is the error, but a name's attributes, a directory made, a file
 * deleted and attributes set are 5, and the free space 15 (PROVISIONAL past
 * the names those asked of: a subdirectory made current, attributes of a
 * directory). A drive not mounted yet answers as one with no medium.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/fs_protocol.h"

/* The reasons, Win32's errors: ERROR_NOT_READY, ERROR_GEN_FAILURE, ERROR_SHARING_VIOLATION, 40. */
#define FS_DRIVE_NO_MEDIUM 21U
#define FS_DRIVE_NO_FILE_SYSTEM 31U
#define FS_DRIVE_FORMATTING 32U
#define FS_DRIVE_LOCKED 40U

static inline uint32_t fs_drive_error(uint32_t op, bool root, uint32_t reason)
{
    /* Win32's ERROR_ACCESS_DENIED and ERROR_INVALID_DRIVE. */
    const uint32_t access_denied = 5U;
    const uint32_t invalid_drive = 15U;

    switch (op) {
    case FS_OP_ATTRIBUTES:
        return root ? reason : access_denied;
    case FS_OP_MAKE_DIRECTORY:
    case FS_OP_DELETE:
    case FS_OP_SET_ATTRIBUTES:
        return access_denied;
    case FS_OP_FREE_SPACE:
        return invalid_drive;
    default:
        return reason;
    }
}

#endif /* _FOREVER95_FS_DRIVE_ERROR_H_ */
