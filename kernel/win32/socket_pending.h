/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SOCKET_PENDING_H_
#define _SOCKET_PENDING_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "handle_table.h"
#include "net_link.h"
#include "shared_objects.h"
#include "sockets.h"

/*
 * Reads and writes of sockets that go on beside the program (ADR-716): what
 * ReadFile and WriteFile leave behind when their OVERLAPPED names an event and
 * there is nothing yet. Each is a record here and no thread waits for it. Once
 * the socket is ready the network process is asked, and its answer goes into
 * the memory of the program that called, whichever one runs then.
 *
 * A call belongs to the handle it was made with, and is over when that is
 * closed, with 0 bytes and its event set, as any other that comes to nothing
 * (Q114OVE, whose sockets had one handle each). So a program that ends leaves
 * none: its sockets are closed first.
 */

/* A call that has begun: the program's own addresses, and what is done of it already. */
typedef struct
{
    uint32_t handle;
    bool send;
    uint32_t bytes;
    uint32_t length;
    uint32_t moved;
    /* Its OVERLAPPED, and the event named there. */
    uint32_t overlapped;
    SharedObject *event;
} PendingCall;

/**
 * @brief Whether the socket has a call in that direction, which any later one comes after
 */
bool socket_pending_any(const Socket *socket, bool send);

/**
 * @brief Let a call of the current process's go on by itself
 *
 * @return false when there is no memory for it
 */
bool socket_pending_add(Socket *socket, const PendingCall *call);

/**
 * @brief Say in the program's OVERLAPPED that a call is over, and set its event
 *
 * @param bytes How many it moved
 */
void socket_pending_say(const PendingCall *call, uint32_t bytes);

/**
 * @brief The socket changed: ask for the calls that can go on now
 */
void socket_pending_look(Socket *socket);

/**
 * @brief There may be a room in the network's region for one that found none
 */
void socket_pending_room(void);

/**
 * @brief The network process has answered one of them
 *
 * @param tag What the request was asked under
 * @param bytes Those that came with the answer
 */
void socket_pending_answered(uint32_t tag, const NetAnswer *answer, const uint8_t *bytes);

/**
 * @brief A handle is about to be closed: the calls made with it are over
 */
void socket_pending_closed(const ProcessHandles *handles, uint32_t handle);

/**
 * @brief The network process ended, and none of its answers comes any more
 */
void socket_pending_unasked(void);

/**
 * @brief How many calls there are, for the tests
 */
uint32_t socket_pending_live(void);

#ifdef __cplusplus
}
#endif

#endif /* _SOCKET_PENDING_H_ */
