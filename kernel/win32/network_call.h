/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETWORK_CALL_H_
#define _NETWORK_CALL_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "socket_pending.h"

/**
 * @brief Private call 0xF0E0 (forever95/net_call.h), for the current process
 *
 * @param call A NET_CALL_*
 * @param at Where the program has its structure
 * @return 0, a NET_ERROR_* or a NET_CALL_* answer
 */
uint32_t network_call_serve(uint32_t call, uint32_t at);

/**
 * @brief What ReadFile and WriteFile do with a socket: receive what there is, or
 *        send all of it, and wait for that unless the socket's calls do not wait
 *
 * @param handle The current process's handle to a socket
 * @param bytes The program's, which it can read, or write
 * @param[out] moved How many bytes; 0 with success is the end of what comes
 * @return 0 or a Winsock error
 */
uint32_t network_call_move(uint32_t handle, bool send, void *bytes, uint32_t length,
                           uint32_t *moved);

/* With an event, ReadFile and WriteFile say no more of what a socket refuses at once (Q114OVR). */
#define NETWORK_CALL_FAILED 0xFFFFFFFFU

/**
 * @brief The same for a call whose OVERLAPPED names an event: it goes on beside the program
 *
 * What there is already is moved at once, and what the program sees is the same: the structure
 * has the count, and the event is set when it is over.
 *
 * @param call The program's handle and addresses, all of them looked at, and the event
 * @return 0, or the error with which it was refused, the structure and the event set as Windows
 * 95 leaves them
 */
uint32_t network_call_start(PendingCall *call);

#ifdef __cplusplus
}
#endif

#endif /* _NETWORK_CALL_H_ */
