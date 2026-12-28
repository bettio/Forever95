/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SOCKETS_H_
#define _SOCKETS_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "net_link.h"
#include "phys.h"
#include "socket_table.h"

/*
 * The sockets handles name (ADR-703), each one of the network process's. The
 * last handle closed has that process close it, which nobody waits for: a
 * program's end closes all of its sockets, and may find no room to ask. A name
 * being looked up is one too, as it is to that process.
 */

/**
 * @brief Say where the sockets' memory comes from, before the first is made
 */
void sockets_use(PhysAllocator *allocator);

/**
 * @brief A page of that memory, SOCKET_PAGE_SIZE bytes on a page's border, or NULL
 */
void *sockets_take_page(void);
void sockets_give_page(void *page);

/**
 * @brief A record for a socket the network process is about to be asked for
 *
 * It has no handle, and goes by itself if the thread ends before the answer.
 *
 * @return NULL when there is no memory
 */
Socket *socket_new(void);

/**
 * @brief The network process has made the socket: from here on it has a number there
 */
void socket_made(Socket *socket, uint32_t number);

/**
 * @brief It has not, or no handle can name it: the record goes, and the socket
 *        with it if there is one
 */
void socket_drop(Socket *socket);

/**
 * @brief One more handle names the socket
 */
void socket_hold(Socket *socket);

/**
 * @brief A handle that named it is closed; the last closes the socket
 *
 * Whoever waits for the socket looks again whether it still has a handle to it.
 */
void socket_release(Socket *socket);

/**
 * @brief The handle closed next is one its program left open: when it is the
 *        last, the connection is cut
 */
void socket_abandoned(Socket *socket);

/**
 * @brief Have the running thread wait until something changes
 *
 * It has looked at what it waits for since it last let go of the kernel lock,
 * and looks again when this returns, whatever the reason.
 *
 * @param socket The one socket it waits for, or NULL for all it marked watched, and the network
 * @param ticks How many ticks to wait at most, or THREAD_NO_DEADLINE
 */
void sockets_wait(Socket *socket, uint32_t ticks);

/**
 * @brief The network's own state has changed, or there is none any more
 */
void sockets_network_changed(void);

/**
 * @brief The socket an owner's number names, or NULL once it is gone
 */
Socket *sockets_find(uint32_t owner);

/**
 * @brief The network process says how a socket is, in an event or an answer
 *
 * @param owner Whose, by its number, which may name none any more
 */
void sockets_told(uint32_t owner, const NetReport *report);

/**
 * @brief The answer came to a request that would have made a socket, whose
 *        thread is gone
 */
void sockets_answered_nobody(uint32_t owner, const NetAnswer *answer);

/**
 * @brief Have the network process close what it has still to, as far as there is room to ask
 */
void sockets_close_left(void);

/**
 * @brief The network process ended: no socket is any use any more
 */
void sockets_server_ended(void);

/**
 * @brief The next one after an owner's number, or after 0 the first; NULL after the last
 */
Socket *sockets_after(uint32_t owner);

/**
 * @brief How many there are, for the tests
 */
uint32_t sockets_live(void);

#ifdef __cplusplus
}
#endif

#endif /* _SOCKETS_H_ */
