/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_NET_TERMS_H_
#define _FOREVER95_NET_TERMS_H_

/*
 * The words the network process and those who use it have for sockets
 * (ADR-697): no header of the stack's behind them, so that another stack
 * could take its place, and none of a program's.
 */

#include <stdint.h>

/* The families of addresses, by Winsock's numbers. */
#define NET_FAMILY_IPV4 2U
#define NET_FAMILY_IPV6 23U
/* A card's own address on an Ethernet, 6 bytes: of a socket of whole frames alone. */
#define NET_FAMILY_ETHERNET 6U

/* As long as the longest address, an IPv6 one. */
#define NET_ADDRESS_MAX 16U

/*
 * An address of whatever family, and a port, which is in the machine's own
 * order. Nothing may take an address to be of four bytes: length says how
 * many of its bytes count, in the network's order.
 */
typedef struct
{
    uint8_t family;
    uint8_t length;
    uint16_t port;
    /* The interface an IPv6 address that is good on one link alone is of; 0 otherwise. */
    uint32_t scope;
    uint8_t bytes[NET_ADDRESS_MAX];
} NetAddress;

_Static_assert(sizeof(NetAddress) == 24, "an address is the same to both sides");

/* What a socket carries, by Winsock's numbers. */
#define NET_KIND_STREAM 1U
#define NET_KIND_DATAGRAM 2U
/* Whole packets, their headers with them; the network process has these for itself. */
#define NET_KIND_RAW 3U
/*
 * A network card of the program's own on the machine's network (ADR-718): it
 * sends and receives whole Ethernet frames, one a request, and has an address
 * of its own, which NET_OP_NAME tells.
 */
#define NET_KIND_FRAMES 4U

/*
 * What a socket is ready for, and what has become of it. Readable is one with
 * something to receive, the stream's end or an error among it, or a
 * connection to accept; writable one that takes something to send.
 */
#define NET_STATE_READABLE 0x01U
#define NET_STATE_WRITABLE 0x02U
#define NET_STATE_URGENT 0x04U
#define NET_STATE_CONNECTING 0x08U
#define NET_STATE_CONNECTED 0x10U
/* The other side of a connection there was sends no more. */
#define NET_STATE_ENDED 0x20U
/* There is an error to tell: a connection was cut, and has ended with it, or could not be made. */
#define NET_STATE_FAILED 0x40U
/* It has a port, whoever chose it. */
#define NET_STATE_BOUND 0x80U
#define NET_STATE_LISTENING 0x100U
/* Nothing more is received because its program wants nothing more, not because that has ended. */
#define NET_STATE_DEAF 0x200U

/*
 * What an echo request came to: ICMP's type and code of the answer, its type
 * of service, and how many routers could still have passed it on.
 */
#define NET_ECHO_TYPE(came) ((came) >> 24)
#define NET_ECHO_CODE(came) ((came) >> 16 & 0xFFU)
#define NET_ECHO_SERVICE(came) ((came) >> 8 & 0xFFU)
#define NET_ECHO_STEPS(came) ((came) & 0xFFU)
/* The types that answer one. */
#define NET_ECHO_REPLY 0U
#define NET_ECHO_UNREACHABLE 3U
#define NET_ECHO_EXPIRED 11U
#define NET_ECHO_BAD_HEADER 12U

/* What a send or a receive may ask. */
#define NET_FLAG_URGENT 0x1U
#define NET_FLAG_PEEK 0x2U
/* Told of a datagram that was longer than the room given for it, whose rest is gone. */
#define NET_FLAG_TRUNCATED 0x8000U

#define NET_SHUTDOWN_RECEIVE 0U
#define NET_SHUTDOWN_SEND 1U
#define NET_SHUTDOWN_BOTH 2U

/* A socket's options. Each is one number, but the last is two: whether, and for how many seconds.
 */
typedef enum
{
    /* It takes a port that another socket has. */
    NetOptionReuseAddress,
    NetOptionKeepAlive,
    NetOptionBroadcast,
    NetOptionUrgentInline,
    NetOptionNoRoute,
    NetOptionNoDelay,
    NetOptionSendBuffer,
    NetOptionReceiveBuffer,
    NetOptionTimeToLive,
    /* Read alone. What ended a stream stays; any other error is gone once it is read. */
    NetOptionError,
    NetOptionKind,
    NetOptionListening,
    NetOptionMaximumSegment,
    NetOptionLinger,
    /*
     * Of datagrams to a group of machines: the address of the interface they
     * go out by, 0 for the one there is, and how many routers may pass them on;
     * and a group whose datagrams the socket is to have, or not any more, with
     * the interface as the second value. An address is a number here as it lies
     * in a packet.
     */
    NetOptionGroupInterface,
    NetOptionGroupHops,
    NetOptionGroupJoin,
    NetOptionGroupLeave
} net_option_t;

/*
 * Errors, by Winsock's numbers, of which those from 10004 on are BSD's with
 * 10000 added.
 */
#define NET_ERROR_BASE 10000U
#define NET_ERROR_ACCESS 10013U
#define NET_ERROR_INVALID 10022U
#define NET_ERROR_TOO_MANY 10024U
#define NET_ERROR_WOULD_BLOCK 10035U
#define NET_ERROR_IN_PROGRESS 10036U
#define NET_ERROR_NOT_SOCKET 10038U
#define NET_ERROR_MESSAGE_SIZE 10040U
#define NET_ERROR_NO_OPTION 10042U
#define NET_ERROR_KIND 10044U
#define NET_ERROR_NOT_SUPPORTED 10045U
#define NET_ERROR_FAMILY 10047U
#define NET_ERROR_IN_USE 10048U
#define NET_ERROR_NOT_AVAILABLE 10049U
#define NET_ERROR_DOWN 10050U
#define NET_ERROR_UNREACHABLE 10051U
#define NET_ERROR_ABORTED 10053U
#define NET_ERROR_RESET 10054U
#define NET_ERROR_NO_BUFFERS 10055U
#define NET_ERROR_CONNECTED 10056U
#define NET_ERROR_NOT_CONNECTED 10057U
#define NET_ERROR_SHUT_DOWN 10058U
#define NET_ERROR_TIMED_OUT 10060U
#define NET_ERROR_REFUSED 10061U
#define NET_ERROR_HOST_UNREACHABLE 10065U

/* Of a name: there is none such; no server answers, or not now; none can; it has no address. */
#define NET_ERROR_NO_SUCH_NAME 11001U
#define NET_ERROR_NAME_LATER 11002U
#define NET_ERROR_NAME_REFUSED 11003U
#define NET_ERROR_NO_ADDRESS 11004U

#endif /* _FOREVER95_NET_TERMS_H_ */
