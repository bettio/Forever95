/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETCLIENT_H_
#define _NETCLIENT_H_

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

/*
 * A client of the network process (forever95/net_protocol.h) for the tests,
 * whose calls wait as a program's blocking ones do, inside init(). They return
 * 0 or a NET_ERROR_*, NET_ERROR_TIMED_OUT when nothing happened for a long
 * time.
 */

/*
 * It is to be in static memory: a client that ends in the middle leaves events
 * behind that name its sockets, and one started after it, by the same program,
 * has the same sockets there.
 */
typedef struct
{
    /* The server's number for it, 0 when it is closed. */
    uint32_t number;
    /* The newest report there was. */
    NetReport known;
} NetSocket;

/* Whether the region is served within some seconds; both are the caller's own. */
bool netclient_start(NetRegion *region, uint32_t channel);

/* How often the server has started, this time among them. */
uint32_t netclient_server_starts(void);

/* What is known of the network itself, by events and by the two calls below: NET_STATE_CONNECTED
 * with a link and an address. */
extern NetSocket netclient_network;

uint32_t netclient_status(NetStatus *status);
uint32_t netclient_configure(uint32_t from, const NetConfiguration *configuration);

/*
 * A request in steps, for several at once: a free slot, with the operation and
 * the socket, NULL for none; the request made; its answer waited for, which
 * frees the slot, whose results stay until the next is taken.
 */
NetSlot *netclient_slot(uint32_t op, const NetSocket *socket);
void netclient_ask(NetSlot *slot);
uint32_t netclient_answer(NetSlot *slot, NetSocket *socket);

/* The states of those asked for that the socket has, or comes to have in time, or 0. */
uint32_t netclient_wait(NetSocket *socket, uint32_t states);

uint32_t netclient_open(NetSocket *socket, uint32_t kind);
uint32_t netclient_close(NetSocket *socket);
uint32_t netclient_bind(NetSocket *socket, const NetAddress *address);
uint32_t netclient_name(NetSocket *socket, bool peer, NetAddress *address);
uint32_t netclient_listen(NetSocket *socket, uint32_t backlog);
uint32_t netclient_accept(NetSocket *listening, NetSocket *made, NetAddress *peer);
uint32_t netclient_connect(NetSocket *socket, const NetAddress *address);
uint32_t netclient_shutdown(NetSocket *socket, uint32_t how);
uint32_t netclient_set_option(NetSocket *socket, net_option_t option, int32_t value);

/* All of a stream's bytes; or one datagram, to an address or with NULL to whom it is connected. */
uint32_t netclient_send(NetSocket *socket, const void *bytes, uint32_t length,
                        const NetAddress *to);

/* A name looked up, or with an address that one's; netclient_close() ends it. What was found, or
 * why nothing was, is waited for with the second. */
uint32_t netclient_look_up(NetSocket *lookup, const char *name, const NetAddress *address);
uint32_t netclient_found(NetSocket *lookup, NetFound *found);

/* What there is, at least a byte unless the stream has ended; or one datagram. */
uint32_t netclient_receive(NetSocket *socket, void *bytes, uint32_t size, NetAddress *from,
                           uint32_t *received);

#endif /* _NETCLIENT_H_ */
