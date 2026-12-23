/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_CALL_H_
#define _FOREVER95_NET_CALL_H_

/*
 * What WSOCK32.DLL asks of the kernel about the network (ADR-702): private
 * call 0xF0E0, with ECX one of the calls below and EDX where its structure is.
 * EAX is 0, or says why not: a NET_ERROR_*, or one of the NET_CALL_* answers,
 * which no network gives.
 */

#include <stdint.h>

#include "forever95/net_protocol.h"

#define NET_CALL 0xF0E0U

/*
 * One request of the network process's, a NetAsk: it is answered at once, as
 * net_protocol.h has it, and what cannot be done yet is
 * NET_ERROR_WOULD_BLOCK here too.
 *
 * A socket is a handle of the program's, and so is a name being looked up:
 * NET_OP_OPEN, NET_OP_ACCEPT and NET_OP_LOOK_UP answer with a new one in
 * results[0], every other operation is asked of one. A program may copy such a
 * handle, or a child inherit it, and CloseHandle closes it, as NET_OP_CLOSE
 * does for a socket alone.
 */
#define NET_CALL_ASK 0U

/* There is no network process, or not any more. */
#define NET_CALL_NO_NETWORK 1U
/* The structure or the bytes it names are not the program's to read, or to write. */
#define NET_CALL_BAD_POINTER 2U
/* No such call, or an operation that is not for programs. */
#define NET_CALL_REFUSED 3U

typedef struct
{
    /* A NET_OP_* and what it takes. */
    uint32_t op;
    uint32_t socket;
    uint32_t arguments[NET_ARGUMENT_OWNER];
    /* Asked with, or answered with. */
    NetAddress address;
    /* The bytes that go with the request, or room for those that come back, and how many. */
    uint32_t data;
    uint32_t length;
    /* What came back; results[0] is how many bytes did, where some do. */
    uint32_t results[NET_RESULTS];
    NetReport report;
} NetAsk;

#endif /* _FOREVER95_NET_CALL_H_ */
