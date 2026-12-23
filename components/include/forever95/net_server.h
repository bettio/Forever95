/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_SERVER_H_
#define _FOREVER95_NET_SERVER_H_

/*
 * What the network process asks of the kernel (ADR-702), beyond Microkit's
 * calls.
 */

#include <stdint.h>

#include "forever95/net_protocol.h"

/*
 * Offer the machine's network to the kernel, which is the region's client from
 * then on, for every program. The region is one of the process's maps, which
 * nobody else maps; the channel is one the start list left unused. The process
 * may offer it before it serves it: what programs ask meanwhile waits until the
 * region's magic is there and the kernel is notified. 1 when the network is
 * taken, 0 when the kernel has one already.
 */
uint32_t forever95_offer_network(NetRegion *region, uint32_t channel);

#endif /* _FOREVER95_NET_SERVER_H_ */
