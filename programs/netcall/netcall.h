/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: our own programs are Windows programs, not kernel code.
 * They are built by a different compiler for a different target and keep the
 * Windows spelling of the API they call.
 */

#ifndef _NETCALL_H_
#define _NETCALL_H_

/*
 * The network as our DLLs ask the kernel for it, by private call 0xF0E0
 * (ADR-702). What returns a DWORD returns 0 or a Winsock error.
 */

#include "forever95/net_call.h"
#include "win32.h"

/**
 * @brief Whether there is a network, if only the one of this machine with itself
 *
 * It may be started first, which takes a moment.
 */
BOOL network_there(void);

/** @brief One of the kernel's NET_CALL_*, with its structure */
DWORD network_call(DWORD call, void *structure);

/** @brief One request, answered at once */
DWORD network_ask(NetAsk *ask);

/**
 * @brief How some sockets are, or the network itself, at once or once one has a state wanted of it
 *
 * @param[out] ready How many have, 0 when the time was over
 */
DWORD network_look(NetWaited *waited, DWORD count, DWORD milliseconds, DWORD *ready);

#endif /* _NETCALL_H_ */
