/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _SOCKET_WATCH_H_
#define _SOCKET_WATCH_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "net_link.h"
#include "socket_table.h"

/*
 * Windows that are told what happens to a socket (ADR-708), for
 * NET_CALL_WATCH. A watch goes with the handle it was asked for by: once that
 * is closed, or its program or the window has gone, nobody is told any more.
 */

#ifdef CONFIG_GUI

/**
 * @brief Watch a socket for the current process, in place of who did before
 *
 * @return 0 or NET_ERROR_INVALID
 */
uint32_t socket_watch_set(Socket *socket, const NetWatch *asked);

/**
 * @brief One was accepted, and is watched as the one that listened
 *
 * @param handle The current process's to the new one
 */
void socket_watch_inherit(Socket *accepted, const Socket *listener, uint32_t handle);

/**
 * @brief The socket may have changed: tell of what is due and so
 */
void socket_watch_look(Socket *socket);

/**
 * @brief A program's request is about to be made: the answer to a call may be
 *        there sooner than that it was made
 */
void socket_watch_asking(Socket *socket, const NetRequest *request);

/**
 * @brief The request was made, after which some events are due again
 *
 * They are told, where they are so, once the socket is looked at; but when the
 * window's own thread made it, once that looks for a message.
 */
void socket_watch_asked(Socket *socket, const NetRequest *request, uint32_t error);

/**
 * @brief The current thread looks for a message: post what its own requests brought
 */
void socket_watch_release(void);

/**
 * @brief A message left a queue: post those there was no room for
 */
void socket_watch_room(void);

#else

/* Where there are no windows, none can be told. */
static inline uint32_t socket_watch_set(Socket *socket, const NetWatch *asked)
{
    (void) socket;
    (void) asked;

    return NET_ERROR_INVALID;
}

static inline void socket_watch_inherit(Socket *accepted, const Socket *listener, uint32_t handle)
{
    (void) accepted;
    (void) listener;
    (void) handle;
}

static inline void socket_watch_look(Socket *socket)
{
    (void) socket;
}

static inline void socket_watch_asking(Socket *socket, const NetRequest *request)
{
    (void) socket;
    (void) request;
}

static inline void socket_watch_asked(Socket *socket, const NetRequest *request, uint32_t error)
{
    (void) socket;
    (void) request;
    (void) error;
}

#endif

#ifdef __cplusplus
}
#endif

#endif /* _SOCKET_WATCH_H_ */
