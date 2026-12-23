/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SERVER_H_
#define _SERVER_H_

#ifdef __cplusplus
extern "C" {
#endif

#include "forever95/net_protocol.h"

/*
 * The network process's side of forever95/net_protocol.h (ADR-698): requests
 * in, answers and events out, over the stack's door. All of it runs in the
 * stack's main function, but for server_changed().
 */

/**
 * @brief Serve a region, whose head is written here
 *
 * @param notify Tells the client that something is there for it
 */
void server_start(NetRegion *region, void (*notify)(void));

/**
 * @brief Answer what has been asked, and tell of the sockets that have changed
 *
 * The client is notified once, when there was anything for it.
 */
void server_serve(void);

/**
 * @brief What the stack's changed() does for a socket of the server's
 *
 * @param owner The owner the server opened it with
 */
void server_changed(void *owner);

#ifdef __cplusplus
}
#endif

#endif /* _SERVER_H_ */
