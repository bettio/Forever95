/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETSERVICE_H_
#define _NETSERVICE_H_

/*
 * Conversations with the service QEMU's own network has for the tests
 * (tools/net_service.py), at 10.0.2.100: so many bytes one way, each held to
 * its place. What goes wrong is said, and so is when a quarter is through, for
 * a test that does something in the middle.
 */

#include <stdbool.h>
#include <stdint.h>

bool netservice_receive(uint32_t size);
bool netservice_send(uint32_t size);

#endif /* _NETSERVICE_H_ */
