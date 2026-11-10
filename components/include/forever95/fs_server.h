/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_FS_SERVER_H_
#define _FOREVER95_FS_SERVER_H_

/*
 * What a file system's server asks of the kernel (ADR-178), beyond
 * Microkit's calls.
 */

#include <stdint.h>

#include "forever95/fs_protocol.h"

/*
 * Offer the drive letter to the kernel. The region is one of the server's
 * maps, which nobody else maps, laid out as FsRegion with its header written;
 * the channel is one the start list left unused. The kernel then notifies
 * the server on that channel when it asks something, and the server may
 * notify the kernel on it once it has answered. 1 when the drive is taken,
 * 0 when it has a volume already.
 */
uint32_t forever95_offer_drive(char letter, FsRegion *region, uint32_t channel);

#endif /* _FOREVER95_FS_SERVER_H_ */
