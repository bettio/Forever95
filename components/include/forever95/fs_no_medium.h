/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_FS_NO_MEDIUM_H_
#define _FOREVER95_FS_NO_MEDIUM_H_

/*
 * What a drive with no medium answers each request, as Windows 95's empty
 * CD-ROM drive did (Q77DRV nomedia): not ready, but a name's attributes, a
 * directory made, a file deleted and attributes set are 5, the root's
 * attributes 21, and the free space 15 (PROVISIONAL past the names it asked
 * of: a subdirectory made current, attributes of a directory). A FAT drive
 * with nothing mounted answers so too, and the CD server for an empty drive
 * (ADR-466).
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/fs_protocol.h"

static inline uint32_t fs_no_medium_error(uint32_t op, bool root)
{
    /* Win32's ERROR_ACCESS_DENIED, ERROR_INVALID_DRIVE and ERROR_NOT_READY. */
    const uint32_t access_denied = 5U;
    const uint32_t invalid_drive = 15U;
    const uint32_t not_ready = 21U;

    switch (op) {
    case FS_OP_ATTRIBUTES:
        return root ? not_ready : access_denied;
    case FS_OP_MAKE_DIRECTORY:
    case FS_OP_DELETE:
    case FS_OP_SET_ATTRIBUTES:
        return access_denied;
    case FS_OP_FREE_SPACE:
        return invalid_drive;
    default:
        return not_ready;
    }
}

#endif /* _FOREVER95_FS_NO_MEDIUM_H_ */
