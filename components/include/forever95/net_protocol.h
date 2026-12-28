/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_PROTOCOL_H_
#define _FOREVER95_NET_PROTOCOL_H_

/*
 * What the network process and the one who uses it, its client, say to each
 * other (ADR-698), in a region both map, laid out as NetRegion.
 *
 * The client writes a request into a free slot, marks it asked and notifies
 * the server, which answers in the same slot, marks it answered and notifies
 * the client. Requests are in flight at once, one a slot, and are taken in the
 * order of their sequence numbers.
 *
 * No request waits for the network. What cannot be done yet is answered with
 * NET_ERROR_WOULD_BLOCK, or NET_ERROR_IN_PROGRESS for a connection that has
 * begun, and an event tells when the socket's state has changed. Waiting is
 * the client's: a blocking call, a select() and a message about a socket are
 * all made of the same events.
 *
 * Each side numbers sockets for itself. A request names one by the server's
 * number; an event by the client's own, its owner, which the request that
 * made the socket brought, so that an event that overtakes that request's
 * answer is of a socket the client knows.
 *
 * What is known of a socket's state comes both with each answer about it and
 * with events. Each such report has a stamp, one more than the last one's:
 * the client keeps the newest and lets an older one pass, as
 * net_stamp_newer() tells.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_terms.h"

#define NET_REGION_MAGIC 0x534E3539U
#define NET_REGION_VERSION 1U
#define NET_SLOTS 16U
#define NET_ARGUMENTS 4U
/* Where a request that makes a socket has its owner; all others have 0 there. */
#define NET_ARGUMENT_OWNER 3U
#define NET_RESULTS 2U

/*
 * Bytes sent and received are in an area apart from the slots, of which the
 * client gives each request the part it wants, in blocks: a few large ones or
 * many small ones at once. The largest datagram takes all of it.
 */
#define NET_BLOCKS 8U
#define NET_BLOCK_SIZE 0x2000U
#define NET_AREA_SIZE (NET_BLOCKS * NET_BLOCK_SIZE)

/* A power of two: the ring's indexes run on past it. */
#define NET_EVENTS 128U

/* A slot's state. */
#define NET_SLOT_FREE 0U
#define NET_SLOT_ASKED 1U
#define NET_SLOT_ANSWERED 2U

/*
 * The requests. Each names what it reads and where it answers; all but
 * NET_OP_OPEN are about the slot's socket.
 *
 * NET_OP_OPEN: arguments[0] the family (NET_FAMILY_*), [1] the kind
 *   (NET_KIND_*, but NET_KIND_RAW), [2] the protocol or 0 for the kind's own,
 *   [3] the owner.
 *   Out: results[0] the socket. An event tells its first state.
 * NET_OP_CLOSE: arguments[0] 1 to cut the connection, else 0: what was still
 *   to be sent goes out behind it, unless NetOptionLinger said to cut, or
 *   something came that nobody received. Events of the socket may still be in
 *   the ring.
 * NET_OP_BIND: address.
 * NET_OP_LISTEN: arguments[0] how many connections may wait to be accepted.
 * NET_OP_ACCEPT: arguments[3] the new socket's owner. Out: results[0] the new
 *   socket, address whom it is connected to; the state is that of the socket
 *   that listens, and an event tells the new one's.
 * NET_OP_CONNECT: address; for datagrams one of the family 0 too, which takes
 *   from the socket whom it was connected to.
 * NET_OP_SEND: arguments[0] NET_FLAG_URGENT or 0; the bytes in the data area;
 *   address where a datagram goes, its family 0 for a connected socket. Out:
 *   results[0] how many bytes were taken, fewer than all of a stream's when
 *   there was no room for more.
 * NET_OP_RECEIVE: arguments[0] NET_FLAG_URGENT and NET_FLAG_PEEK; data_length
 *   the room there is. Out: the bytes in the data area; results[0] how many, 0 for a
 *   stream that has ended; [1] NET_FLAG_TRUNCATED or 0; address who sent a
 *   datagram, its family 0 for a stream.
 * NET_OP_SHUTDOWN: arguments[0] NET_SHUTDOWN_*.
 * NET_OP_NAME: arguments[0] 1 for the other side's address, 0 for the
 *   socket's own. Out: address.
 * NET_OP_SET_OPTION: arguments[0] a net_option_t, [1] and [2] its values.
 * NET_OP_GET_OPTION: arguments[0] a net_option_t. Out: results, its values.
 * NET_OP_STATE: nothing. Out: the socket's state, as with any other.
 * NET_OP_STATUS: no socket; room for a NetStatus in the data area. Out: it,
 *   results[0] its size, and the network's own state, for a client that begins
 *   after the last event told of it.
 * NET_OP_CONFIGURE: no socket; arguments[0] where the machine's address is to
 *   come from (NET_FROM_*), with a NetConfiguration in the data area when it
 *   is NET_FROM_FIXED. It is answered before the address is in use, which an
 *   event tells. NET_FROM_LEASE renews the lease there is; a NetConfiguration
 *   with it has what goes before the server's word, any of the gateway, the
 *   name servers and the domain. A lease that is not wanted any more is given
 *   back, with NET_FROM_NOWHERE too.
 * NET_OP_LOOK_UP: no socket; arguments[0] the family of the addresses wanted,
 *   [3] the owner; the name in the data area, with no 0 behind it. With
 *   address, the other way round: its name, and no data. Out: results[0] the
 *   lookup, a number like a socket's, whose state is NET_STATE_CONNECTING
 *   until it is over, then NET_STATE_READABLE, or NET_STATE_FAILED with the
 *   error (NET_ERROR_NO_SUCH_NAME and those after it). NET_OP_RECEIVE takes
 *   the NetFound then, NET_OP_STATE asks how it is, and NET_OP_CLOSE ends it,
 *   over or not.
 * NET_OP_ECHO: no socket; ask address, by ICMP, to send the bytes in the data
 *   area back, as PING does; arguments[0] how many routers may pass that on, 0
 *   for as many as other packets, [1] its type of service, [2] 1 when no
 *   router is to cut it into pieces, [3] the owner. Out: results[0] the
 *   request, a number like a socket's, whose state is NET_STATE_CONNECTING
 *   until it is answered, then NET_STATE_READABLE. NET_OP_RECEIVE takes the
 *   answer then: the bytes that came back, results[0] how many, [1] what it
 *   was (NET_ECHO_TYPE() and those after it), address who sent it.
 *   NET_OP_STATE asks how it is, and NET_OP_CLOSE ends it, answered or not.
 */
#define NET_OP_OPEN 1U
#define NET_OP_CLOSE 2U
#define NET_OP_BIND 3U
#define NET_OP_LISTEN 4U
#define NET_OP_ACCEPT 5U
#define NET_OP_CONNECT 6U
#define NET_OP_SEND 7U
#define NET_OP_RECEIVE 8U
#define NET_OP_SHUTDOWN 9U
#define NET_OP_NAME 10U
#define NET_OP_SET_OPTION 11U
#define NET_OP_GET_OPTION 12U
#define NET_OP_STATE 13U
#define NET_OP_STATUS 14U
#define NET_OP_CONFIGURE 15U
#define NET_OP_LOOK_UP 16U
#define NET_OP_ECHO 17U

/*
 * The owner of an event that is about the network itself, which no socket's
 * may be. Its state is NET_STATE_CONNECTED while the machine has a link and an
 * address, NET_STATE_CONNECTING while it has a link and an address is to come,
 * and NET_STATE_FAILED while none is; its error is NET_ERROR_IN_USE when the
 * address typed in is another machine's. The process begins by telling it.
 */
#define NET_OWNER_NETWORK 0U

/*
 * Where the machine's address comes from: nowhere yet; whoever typed it in; a
 * DHCP server, which lends it; or the machine itself, which takes one of
 * 169.254.x.x while no server lends it any. The last cannot be asked for: it
 * is a part of asking for a lease, which is what is done until something else
 * is wanted.
 */
#define NET_FROM_NOWHERE 0U
#define NET_FROM_FIXED 1U
#define NET_FROM_LEASE 2U
/* Introduced in Windows 98; not in Windows 95. */
#define NET_FROM_ITSELF 3U

#define NET_NAME_SERVERS 3U

/* The longest name there can be, as text with a 0 behind it. */
#define NET_NAME_SIZE 256U

/* What a machine is given to be on a network. An address of the family 0 is none. */
typedef struct
{
    NetAddress address;
    /* How many of its first bits are the network's. */
    uint32_t prefix;
    NetAddress gateway;
    NetAddress name_servers[NET_NAME_SERVERS];
    /* What its machines' names end in, so that one is found by the part before that. */
    char domain[NET_NAME_SIZE];
} NetConfiguration;

/* What a lookup has found. */
#define NET_FOUND_ADDRESSES 16U

typedef struct
{
    /* The host's own name, and the one asked for, in full, where that stands for it. */
    char name[NET_NAME_SIZE];
    char alias[NET_NAME_SIZE];
    uint32_t count;
    NetAddress addresses[NET_FOUND_ADDRESSES];
} NetFound;

#define NET_LENT_FOR_EVER 0xFFFFFFFFU

typedef struct
{
    /* 1 with a network card, and with a link on it. */
    uint32_t card;
    uint32_t link;
    uint8_t hardware_address[6];
    uint8_t reserved[2];
    /* What is in use now, and where it is from. */
    uint32_t from;
    NetConfiguration now;
    /*
     * Of an address that is lent: by whom, for how many seconds it has been,
     * and how many are left, NET_LENT_FOR_EVER where it has no end.
     */
    NetAddress lender;
    uint32_t lent_for;
    uint32_t lent_left;
    /* 1 while the network is asked for an address, whether one is in use or not. */
    uint32_t asking;
    /* How often the card's driver has started. */
    uint32_t driver_starts;
    /* Since the network process started; the lost ones came, and there was no memory for them. */
    uint32_t frames_received;
    uint32_t frames_sent;
    uint32_t frames_lost;
} NetStatus;

/* What is known of a socket: its NET_STATE_*, and the error it has to tell, if it has one. */
typedef struct
{
    uint32_t stamp;
    uint32_t state;
    uint32_t error;
    /* How many bytes there are to receive. */
    uint32_t waiting;
} NetReport;

typedef struct
{
    uint32_t state;
    uint32_t sequence;
    uint32_t op;
    uint32_t socket;
    uint32_t arguments[NET_ARGUMENTS];
    NetAddress address;
    /* The part of the data area that is this request's. */
    uint32_t data_offset;
    uint32_t data_length;
    /* A NET_ERROR_*, 0 for success. */
    uint32_t error;
    uint32_t results[NET_RESULTS];
    /*
     * The socket's state after the request, or the network's own after one
     * about that; the stamp is 0 where there is neither.
     */
    NetReport report;
} NetSlot;

typedef struct
{
    uint32_t owner;
    NetReport report;
} NetEvent;

/*
 * The server adds events at the tail, the client takes them at the head, each
 * after it has written, or read, what is there. With no room for one, the
 * server says that it waits; the client, having taken some, notifies it then.
 * None is lost meanwhile: an event tells of a state, not of a change, and goes
 * out with the newest.
 */
typedef struct
{
    uint32_t magic;
    uint32_t version;
    volatile uint32_t event_tail;
    volatile uint32_t event_head;
    volatile uint32_t events_wait;
    /*
     * Counts the starts of a server that finds the region as the one before it
     * left it: a client that sees it change has no sockets any more.
     */
    uint32_t starts;
    uint32_t reserved[2];
    NetSlot slot[NET_SLOTS];
    NetEvent event[NET_EVENTS];
} NetRegionHead;

/* The data area begins on a page of its own. */
#define NET_REGION_HEAD_SIZE 0x1000U

typedef struct
{
    NetRegionHead head;
    uint8_t padding[NET_REGION_HEAD_SIZE - sizeof(NetRegionHead)];
    uint8_t data[NET_AREA_SIZE];
} NetRegion;

_Static_assert(sizeof(NetRegion) == 0x11000, "what the system descriptions give the region");

/* Whether a report is newer than another; one never seen has the stamp 0, which no report gets. */
static inline bool net_stamp_newer(uint32_t stamp, uint32_t than)
{
    return than == 0 || (int32_t) (stamp - than) > 0;
}

#endif /* _FOREVER95_NET_PROTOCOL_H_ */
