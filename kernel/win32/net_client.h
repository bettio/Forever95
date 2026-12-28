/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NET_CLIENT_H_
#define _NET_CLIENT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "component.h"
#include "net_link.h"

/*
 * The network process seen from the kernel (ADR-702): it offers the machine's
 * network once, and the kernel is its one client for all programs. A thread
 * that asks for something takes a room of the region, asks, waits for the
 * answer, which comes at once whatever it is, and gives the room back: no
 * thread keeps one while it waits for the network itself.
 */

/**
 * @brief Take the network process's offer
 *
 * @return false when there is a network already
 */
bool net_client_offer(Component *server, ComponentRegion *region, uint32_t channel);

/**
 * @brief The network process notified the kernel's end: take its answers and events
 */
void net_client_notified(void);

/**
 * @brief A component ended: with the network process every wait for it does
 */
void net_client_server_ended(const Component *server);

/**
 * @brief Whether an offer stands
 */
bool net_client_offered(void);

/**
 * @brief The newest report of the network's own state, its stamp 0 before there is one
 */
const NetReport *net_client_state(void);

/**
 * @brief Take a room for the running thread, which waits for one if it has to
 *
 * It waits too while the process does not serve its region yet. Other threads
 * run meanwhile: what the caller knew of a handle has to be looked at again.
 *
 * @param bytes How many bytes go with the request or its answer, NET_AREA_SIZE at most
 * @param[out] room_out The room's number
 * @return false when there is no network, or not any more
 */
bool net_client_take_room(uint32_t bytes, uint32_t *room_out);

/**
 * @brief Where the bytes of the running thread's room are
 */
uint8_t *net_client_room_bytes(uint32_t room);

/**
 * @brief Ask in the running thread's room, and wait for the answer
 *
 * @return false when the process ended, and the room with it
 */
bool net_client_ask(uint32_t room, const NetRequest *request, NetAnswer *answer);

/**
 * @brief A room for a request that no thread waits for, now or not at all
 *
 * Every thread that waits for one comes first.
 */
bool net_client_try_room(uint32_t bytes, uint32_t *room_out);

/**
 * @brief Give such a room back, unasked
 */
void net_client_return_room(uint32_t room);

/**
 * @brief Ask in such a room, which goes back by itself with the answer
 *
 * @param tag Not 0: what socket_pending_answered() is told the answer under
 */
void net_client_ask_beside(uint32_t room, const NetRequest *request, uint32_t tag);

/**
 * @brief Ask for a socket to be closed, which nobody waits for
 *
 * @param socket The process's number for it
 * @param cut Whether its connection is cut
 * @return false when there is no room to ask now
 */
bool net_client_close(uint32_t socket, bool cut);

/**
 * @brief Give the running thread's room back
 */
void net_client_give_room(uint32_t room);

/**
 * @brief Give up the room a thread held that is ended in the middle of its request
 *
 * One whose request the process has goes back with the answer.
 *
 * @param held What the thread's wait says of it (thread_pool.h), which may be of an earlier offer
 */
void net_client_abandon_room(uint32_t held);

/**
 * @brief How many rooms are taken, for the tests
 */
uint32_t net_client_rooms_taken(void);

#ifdef __cplusplus
}
#endif

#endif /* _NET_CLIENT_H_ */
