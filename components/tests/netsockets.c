/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process (ADR-698) that talks to itself through it:
 * streams and datagrams as large as they come, several requests at once, a
 * connection refused, two hundred connections at the same time, more that end
 * at the same moment than the ring has room to tell of, and a machine whose
 * memory is all in other hands for a while.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/memory.h"
#include "microkit.h"
#include "netclient.h"

#define NETWORK 0U
#define STREAM_SIZE 200000U
#define PIECE_SIZE 3000U
#define DATAGRAM_MAX 65507U
#define DATAGRAM_BUFFER 200000
#define TOGETHER 8U
#define MANY 200U
/* The stack lets some more than this wait to be accepted; twice as many are more than NET_EVENTS.
 */
#define WAITING 100U
/* More than the stack has room for in all the memory it may take. */
#define SOCKETS 8000U
#define LARGEST_PIECE 0x400000U
#define PAGE 0x1000U
#define ROUNDS 6U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

static uint8_t bytes[DATAGRAM_MAX];
static uint8_t got[DATAGRAM_MAX];

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

static NetAddress self(uint16_t port)
{
    return (NetAddress) {
        .family = NET_FAMILY_IPV4, .length = 4, .port = port, .bytes = {127, 0, 0, 1}};
}

/* A socket at a port the stack chooses, listening when it is a stream's. */
static bool open_bound(NetSocket *socket, uint32_t kind, NetAddress *address)
{
    NetAddress any = self(0);

    return netclient_open(socket, kind) == 0 && netclient_bind(socket, &any) == 0 &&
           netclient_name(socket, false, address) == 0 && address->port != 0 &&
           (kind != NET_KIND_STREAM || netclient_listen(socket, MANY) == 0);
}

static uint8_t byte_at(uint32_t place)
{
    return (uint8_t) (place * 13U + place / 253U);
}

static void hold_a_stream(void)
{
    static NetSocket listening;
    static NetSocket client;
    static NetSocket server;
    NetAddress address;
    NetAddress peer;
    NetAddress name;
    uint32_t received = 0;
    uint32_t sent = 0;
    uint32_t length = 0;
    bool right = open_bound(&listening, NET_KIND_STREAM, &address) &&
                 netclient_open(&client, NET_KIND_STREAM) == 0 &&
                 netclient_connect(&client, &address) == 0 &&
                 netclient_accept(&listening, &server, &peer) == 0;

    say("a connection", right && netclient_name(&client, false, &name) == 0 &&
                            memcmp(&name, &peer, sizeof(name)) == 0);

    /* Who sends a little and then waits for it would else wait for a delayed acknowledgement too.
     */
    right = right && netclient_set_option(&client, NetOptionNoDelay, 1) == 0;
    while (right && received < STREAM_SIZE) {
        if (sent < STREAM_SIZE) {
            uint32_t size = STREAM_SIZE - sent < PIECE_SIZE ? STREAM_SIZE - sent : PIECE_SIZE;

            for (uint32_t i = 0; i < size; i++) {
                bytes[i] = byte_at(sent + i);
            }
            right = netclient_send(&client, bytes, size, NULL) == 0;
            sent += size;
        }
        right = right && netclient_receive(&server, got, sizeof(got), &peer, &length) == 0 &&
                length != 0;
        for (uint32_t i = 0; right && i < length; i++) {
            right = got[i] == byte_at(received + i);
        }
        received += length;
    }
    say("a stream", right && received == STREAM_SIZE);
    say("its end", netclient_shutdown(&client, NET_SHUTDOWN_SEND) == 0 &&
                       netclient_receive(&server, got, 1, &peer, &length) == 0 && length == 0 &&
                       (server.known.state & NET_STATE_ENDED) != 0);
    netclient_close(&client);
    netclient_close(&server);
    netclient_close(&listening);

    say("a connection refused", netclient_open(&client, NET_KIND_STREAM) == 0 &&
                                    netclient_connect(&client, &address) == NET_ERROR_REFUSED);
    netclient_close(&client);
}

static void hold_datagrams(void)
{
    static NetSocket one;
    static NetSocket other;
    NetAddress here;
    NetAddress there;
    NetAddress from;
    NetSlot *slots[TOGETHER];
    uint32_t length = 0;
    bool right = open_bound(&one, NET_KIND_DATAGRAM, &here) &&
                 open_bound(&other, NET_KIND_DATAGRAM, &there) &&
                 netclient_set_option(&one, NetOptionSendBuffer, DATAGRAM_BUFFER) == 0 &&
                 netclient_set_option(&other, NetOptionReceiveBuffer, DATAGRAM_BUFFER) == 0;

    for (uint32_t i = 0; i < sizeof(bytes); i++) {
        bytes[i] = byte_at(i);
    }
    right = right && netclient_send(&one, bytes, sizeof(bytes), &there) == 0 &&
            netclient_receive(&other, got, sizeof(got), &from, &length) == 0;
    say("the largest datagram", right && length == sizeof(bytes) &&
                                    memcmp(bytes, got, sizeof(bytes)) == 0 &&
                                    memcmp(&from, &here, sizeof(from)) == 0);

    /* Each its own request in its own block, all made before any is answered. */
    for (uint32_t i = 0; right && i < TOGETHER; i++) {
        slots[i] = netclient_slot(NET_OP_SEND, &one);
        slots[i]->address = there;
        slots[i]->data_offset = i * NET_BLOCK_SIZE;
        slots[i]->data_length = i + 1U;
        netclient_ask(slots[i]);
    }
    for (uint32_t i = 0; right && i < TOGETHER; i++) {
        right = netclient_answer(slots[i], &one) == 0 && slots[i]->results[0] == i + 1U;
    }
    for (uint32_t i = 0; right && i < TOGETHER; i++) {
        right =
            netclient_receive(&other, got, sizeof(got), &from, &length) == 0 && length == i + 1U;
    }
    say("several at once, in their order", right);
    netclient_close(&one);
    netclient_close(&other);
}

/* Every connection there before the first byte goes, each byte to where it belongs. */
static void hold_many(void)
{
    static NetSocket listening;
    static NetSocket clients[MANY];
    static NetSocket servers[MANY];
    static uint8_t reached[MANY];
    NetAddress address;
    NetAddress peer;
    uint32_t length = 0;
    bool right = open_bound(&listening, NET_KIND_STREAM, &address);

    memset(reached, 0, sizeof(reached));
    for (uint32_t i = 0; right && i < MANY; i++) {
        right = netclient_open(&clients[i], NET_KIND_STREAM) == 0 &&
                netclient_connect(&clients[i], &address) == 0 &&
                netclient_accept(&listening, &servers[i], &peer) == 0;
    }
    say("two hundred connections", right);
    for (uint32_t i = 0; right && i < MANY; i++) {
        bytes[0] = (uint8_t) i;
        right = netclient_send(&clients[i], bytes, 1, NULL) == 0;
    }
    for (uint32_t i = 0; right && i < MANY; i++) {
        right =
            netclient_receive(&servers[i], got, sizeof(got), &peer, &length) == 0 && length == 1;
        reached[got[0]]++;
        right = right && netclient_send(&servers[i], got, 1, NULL) == 0;
    }
    for (uint32_t i = 0; right && i < MANY; i++) {
        right = netclient_receive(&clients[i], got, sizeof(got), &peer, &length) == 0 &&
                length == 1 && got[0] == (uint8_t) i && reached[i] == 1;
    }
    say("each with its own bytes", right);
    for (uint32_t i = 0; i < MANY; i++) {
        right = netclient_close(&clients[i]) == 0 && netclient_close(&servers[i]) == 0 && right;
    }
    say("all closed", right);
    netclient_close(&listening);
}

/*
 * Connections that nobody has accepted end with the socket they wait at: here
 * two sockets', closed by two requests together, more than the ring of events
 * has room for before one is taken.
 */
static void hold_the_ring(void)
{
    static NetSocket listening[2];
    static NetSocket clients[2][WAITING];
    NetSlot *slots[2];
    NetAddress address;
    bool right = true;

    for (uint32_t i = 0; i < 2U; i++) {
        right = right && open_bound(&listening[i], NET_KIND_STREAM, &address);
        for (uint32_t j = 0; right && j < WAITING; j++) {
            right = netclient_open(&clients[i][j], NET_KIND_STREAM) == 0 &&
                    netclient_connect(&clients[i][j], &address) == 0;
        }
    }
    say("connections nobody accepts", right);

    for (uint32_t i = 0; i < 2U; i++) {
        slots[i] = netclient_slot(NET_OP_CLOSE, &listening[i]);
        netclient_ask(slots[i]);
    }
    for (uint32_t i = 0; i < 2U; i++) {
        right = netclient_answer(slots[i], NULL) == 0 && right;
    }
    for (uint32_t i = 0; right && i < 2U * WAITING; i++) {
        right = netclient_wait(&clients[i / WAITING][i % WAITING], NET_STATE_FAILED) != 0;
    }
    say("more ends at once than the ring holds", right);
    for (uint32_t i = 0; i < 2U * WAITING; i++) {
        netclient_close(&clients[i / WAITING][i % WAITING]);
    }
}

/* All the machine has left, to the last page; each piece says where the one before it is. */
static void **take_all_memory(void)
{
    void **last = NULL;

    for (uint32_t size = LARGEST_PIECE; size >= PAGE; size /= 2U) {
        for (;;) {
            void **piece = forever95_memory_take(size);

            if (piece == NULL) {
                break;
            }
            *piece = last;
            last = piece;
        }
    }

    return last;
}

static void give_all_memory(void **last)
{
    while (last != NULL) {
        void **piece = last;

        last = *piece;
        forever95_memory_give(piece);
    }
}

/*
 * The machine's memory is all taken, as large programs take it, by one who
 * wants something of the network process at the same time. That has what it
 * holds, and says no once it is too little: did it wait for more, it would wait
 * for the one who waits for its answer. When there is some again, the next who
 * asks has it. Each time some more of another kind come first, so that not the
 * same request finds the last page gone.
 */
static void do_without_memory(void)
{
    static NetSocket sockets[SOCKETS];
    static NetSocket another;
    bool told = true;
    bool at_once = true;
    bool closed = true;

    for (uint32_t streams = 0; streams < ROUNDS; streams++) {
        uint32_t opened = 0;
        uint32_t error = 0;
        void **memory = take_all_memory();

        while (error == 0 && opened < SOCKETS) {
            error = netclient_open(&sockets[opened],
                                   opened < streams ? NET_KIND_STREAM : NET_KIND_DATAGRAM);
            opened += error == 0 ? 1U : 0U;
        }
        told = told && error == NET_ERROR_NO_BUFFERS;
        give_all_memory(memory);
        at_once = at_once && netclient_open(&another, NET_KIND_STREAM) == 0 &&
                  netclient_close(&another) == 0;
        for (uint32_t i = 0; i < opened; i++) {
            closed = netclient_close(&sockets[i]) == 0 && closed;
        }
    }
    say("no memory left, and told so", told);
    say("some again, and there at once", at_once);
    say("each of them closed", closed);
    hold_many();
}

void init(void)
{
    if (!netclient_start((NetRegion *) network_region, NETWORK)) {
        say("a network process", false);
        return;
    }
    hold_a_stream();
    hold_datagrams();
    hold_many();
    hold_the_ring();
    do_without_memory();
    microkit_dbg_puts("done\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
