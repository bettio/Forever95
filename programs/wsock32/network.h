/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETWORK_H_
#define _NETWORK_H_

/*
 * The network as WSOCK32.DLL has it (ADR-704): what the kernel answers at
 * once, by private call 0xF0E0, and the waits that a program's calls are made
 * of. Each of these returns 0 or a Winsock error.
 */

#include "forever95/net_call.h"
#include "winsock.h"

/* What this DLL has for itself in a socket's word NET_NOTE_FLAGS. */
#define NOTED_DATAGRAMS 0x100UL
#define NOTED_SHUT_RECEIVE 0x200UL
#define NOTED_URGENT_INLINE 0x400UL
#define NOTED_DEBUG 0x800UL
/* A select that waited has said that the socket could not be connected. */
#define NOTED_FAILURE_TOLD 0x1000UL
/* And its own words: the sizes a program gave the buffers, and one more. */
#define NOTE_RECEIVE_BUFFER 3UL
#define NOTE_SEND_BUFFER 4UL

/**
 * @brief Whether there is a network, if only the one of this machine with itself
 *
 * It may be started first, which takes a moment.
 */
BOOL network_there(void);

DWORD network_ask(NetAsk *ask);

/** @brief One that needs nothing but a number */
DWORD network_ask_of(SOCKET s, DWORD op, DWORD argument);

/** @brief Change bits of one of a socket's words */
DWORD network_note(SOCKET s, DWORD which, DWORD keep, DWORD set);

/**
 * @brief What every call on a socket begins with, before it looks at anything else
 *
 * @param[out] look The socket's states, its error and its flags as they are now
 * @return The calling thread's own, or NULL with the last error set
 */
WinsockThread *socket_enter(SOCKET s, NetWaited *look);

/**
 * @brief Wait as a blocking call does, with the thread's hook, until one of
 *        several has a state wanted of it or the time is over
 *
 * @param milliseconds NET_WAIT_FOR_EVER for any time
 * @param[out] ready How many have, 0 when the time was over
 */
DWORD network_wait(WinsockThread *thread, NetWaited *waited, DWORD count, DWORD milliseconds,
                   DWORD *ready);

/** @brief The same for one socket: a time that is over is WSAETIMEDOUT */
DWORD socket_wait(WinsockThread *thread, NetWaited *one, DWORD states, DWORD milliseconds);

/**
 * @brief Wait for the machine's first address, while one is to come, before
 *        anything is asked of the network outside
 *
 * @return 0 also when none came, or what ended the wait
 */
DWORD network_await_address(WinsockThread *thread);

/** @brief Whether a connection could not be made: one that was cut has ended as well */
BOOL never_connected(DWORD states);

/** @brief What most calls end with: 0, or SOCKET_ERROR and the last error */
int socket_answer(DWORD error);

/**
 * @brief An address as a program gives it
 *
 * @return WSAEFAULT or WSAEAFNOSUPPORT for what is none
 */
DWORD address_read(const void *name, int length, NetAddress *out);

/** @brief Whether the way there leads out of this machine */
BOOL address_is_outside(const NetAddress *address);

/** @brief Whether there is room for an address that a program wants to be told */
BOOL address_fits(const void *name, const int *length);

/** @brief Tell the program, where it gave room for both */
void address_write(void *name, int *length, const NetAddress *from);

#endif /* _NETWORK_H_ */
