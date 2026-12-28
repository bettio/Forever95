/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _STACK_H_
#define _STACK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_terms.h"

/*
 * The door to the TCP/IP stack (ADR-697): all that the network process knows
 * of the stack inside it. Whoever puts another stack in this one's place
 * writes these functions, and nothing else changes. NetBSD's is behind them,
 * in netbsd/.
 *
 * All but stack_start(), stack_run() and stack_wake() are called from inside
 * the main function given to stack_start(). None waits, but stack_wait():
 * what cannot be done yet, for want of memory too, is answered with
 * NET_ERROR_WOULD_BLOCK, and the changed() given to stack_start() is told
 * when it might be. Those that return a number return 0 or a NET_ERROR_*.
 */

typedef struct StackSocket StackSocket;

typedef struct
{
    /* The network process's own work, on a thread of the stack's; it does not return. */
    void (*main)(void);
    /*
     * Something may have changed about the socket opened with this owner.
     * It is told from the middle of the stack's work: it may note it and
     * call stack_wake(), and nothing more.
     */
    void (*changed)(void *owner);
} StackClient;

typedef struct
{
    /* The NET_STATE_* that hold. */
    uint32_t state;
    /* The NET_ERROR_* that NetOptionError would take, or 0. */
    uint32_t error;
    /* How many bytes there are to receive. */
    uint32_t waiting;
} StackState;

/**
 * @brief Make the stack ready to start, with its memory bounded
 *
 * It starts, and then the client's main, within the first stack_run().
 */
void stack_start(const StackClient *client, uint32_t memory_limit);

/**
 * @brief Let the stack and the client's main go on until neither can
 *
 * @return For how many nanoseconds there is nothing to do, or UINT64_MAX for ever
 */
uint64_t stack_run(void);

/**
 * @brief Wait, from the client's main, for stack_wake() or a time
 *
 * A stack_wake() since the last wait ends it at once. It may end before
 * either too: whoever waits looks again at what it waits for.
 */
void stack_wait(uint64_t until);
void stack_wake(void);

/**
 * @brief Let the stack do, from the client's main, what it was given to do
 *
 * What was sent to this machine itself has come when this returns. It waits
 * for no time and for no other machine, and not without end: a stack that
 * always has more to do goes on with it afterwards.
 */
void stack_settle(void);

/**
 * @brief Memory out of the stack's own share, for whoever is in front of it
 *
 * @return size bytes, whatever they were, or NULL
 */
void *stack_take(uint32_t size);
void stack_give(void *memory);

/**
 * @brief A new socket
 *
 * One of NET_KIND_RAW sends and is given whole IPv4 packets, in the network's
 * order of bytes: of those sent the stack fills in the source, where that is
 * 0, and the header's checksum; of those that came the header's length says
 * nothing.
 *
 * @param protocol The protocol's number, or 0 for the kind's own
 * @param owner What changed() is told for it
 */
uint32_t stack_open(uint32_t family, uint32_t kind, uint32_t protocol, void *owner,
                    StackSocket **out);

/**
 * @brief Close a socket: what it has still to send goes out behind this
 *
 * Whatever comes of it, the socket is no more.
 *
 * @param cut The connection ends here instead, and the other side is told so, as it is when there
 *            is something the socket never received
 */
void stack_close(StackSocket *socket, bool cut);

/**
 * @brief Give a socket its address and port, or one that nobody has for port 0
 *
 * NET_ERROR_IN_USE when another socket is open at the very same ones, unless
 * NetOptionReuseAddress is set on this one. One at every address and one at a
 * single address may have a port together, and a connection that is over holds none.
 */
uint32_t stack_bind(StackSocket *socket, const NetAddress *address);
uint32_t stack_listen(StackSocket *socket, uint32_t backlog);

/**
 * @brief Take the connection that has waited longest
 *
 * @param[out] out The connection's own socket
 * @param[out] peer Who it is with
 */
uint32_t stack_accept(StackSocket *socket, void *owner, StackSocket **out, NetAddress *peer);

/**
 * @brief Connect, or begin to, which NET_ERROR_IN_PROGRESS says
 *
 * When nothing comes of it, it can be tried again. A socket for datagrams
 * hears its peer alone from then on, and loses what came before; an address of
 * the family 0 takes the peer from it.
 */
uint32_t stack_connect(StackSocket *socket, const NetAddress *address);

/**
 * @brief Send a whole datagram; or of a stream's bytes all there are, as soon as there is any room
 *
 * @param flags NET_FLAG_URGENT, or 0
 * @param to Where a datagram goes, or NULL
 * @param[out] sent How many bytes were taken
 */
uint32_t stack_send(StackSocket *socket, const void *bytes, uint32_t length, uint32_t flags,
                    const NetAddress *to, uint32_t *sent);

/**
 * @brief Receive what there is, up to size bytes, or one datagram
 *
 * @param[in,out] flags NET_FLAG_URGENT and NET_FLAG_PEEK; NET_FLAG_TRUNCATED comes back
 * @param[out] from Who sent a datagram; its family is 0 for a stream
 * @param[out] received How many bytes there were; 0 for a stream that has ended
 */
uint32_t stack_receive(StackSocket *socket, void *bytes, uint32_t size, uint32_t *flags,
                       NetAddress *from, uint32_t *received);

uint32_t stack_shutdown(StackSocket *socket, uint32_t how);

/**
 * @brief The socket's own address, or its peer's
 */
uint32_t stack_name(StackSocket *socket, bool peer, NetAddress *address);

/**
 * @brief An option, a number, or two for NetOptionLinger
 */
uint32_t stack_set_option(StackSocket *socket, net_option_t option, const int32_t values[2]);
uint32_t stack_get_option(StackSocket *socket, net_option_t option, int32_t values[2]);

void stack_state(StackSocket *socket, StackState *out);

/*
 * A network card: Ethernet frames, with no checksum of theirs, to and from
 * whoever has the card.
 */

typedef struct StackCard StackCard;

#define STACK_CARD_ADDRESS_SIZE 6U

typedef struct
{
    /*
     * A place for the largest frame, or NULL when there is none now, and the
     * frame in the last one given, to be sent. Both are called from the
     * middle of the stack's work, and wait for nothing.
     */
    uint8_t *(*place)(void *owner);
    void (*send)(void *owner, uint8_t *place, uint32_t length);
    /* Whether somebody listens to a group of machines, whose frames are wanted then. */
    void (*groups)(void *owner, bool listens);
} StackCardDriver;

/*
 * What a card is given: its address, how many of that one's first bits are
 * its network's, and the router to all others, whose family is 0 for none.
 */
typedef struct
{
    NetAddress address;
    uint32_t prefix;
    NetAddress gateway;
} StackAddress;

/**
 * @brief Give the stack a card, by its hardware address
 *
 * @param owner What the driver's functions are called with
 */
uint32_t stack_card_open(const uint8_t address[STACK_CARD_ADDRESS_SIZE],
                         const StackCardDriver *driver, void *owner, StackCard **out);

/**
 * @brief A frame that came, which the stack copies
 *
 * @return false when it was lost for want of memory
 */
bool stack_card_receive(StackCard *card, const uint8_t *bytes, uint32_t length);

/**
 * @brief There are places again, after the driver's place() said that there was none
 */
void stack_card_ready(StackCard *card);

/**
 * @brief The card's one address, in the place of the last; NULL takes it away
 *
 * Whether another machine has it already is not looked at here.
 */
uint32_t stack_card_set_address(StackCard *card, const StackAddress *to);

#ifdef __cplusplus
}
#endif

#endif /* _STACK_H_ */
