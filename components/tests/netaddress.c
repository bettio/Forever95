/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process that follows the machine's address
 * (ADR-700). On a network with a server: the one it lends, one typed in, a
 * lent one again and none, each used for a conversation with another machine,
 * and whether one is to come.
 * On one without: the one the machine gives itself, used for a conversation
 * with itself, as there is nobody else.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netclient.h"
#include "netservice.h"

#define NETWORK 0U
#define PORT 2000U
#define TALK_SIZE 20000U

/* How long an address may take: three questions to nobody, and what an own one takes. */
#define LOOK_MS 100U
#define LOOKS 400U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

static const NetConfiguration typed = {
    .address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 77}},
    .prefix = 24,
    .gateway = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 2}},
};
/* The same but for the address, and then but for the way out. */
static const NetConfiguration typed_after = {
    .address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 78}},
    .prefix = 24,
    .gateway = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 2}},
};
static const NetConfiguration typed_closed = {
    .address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 78}},
    .prefix = 24,
};
static const NetConfiguration none;

static NetStatus status;

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

/* Whether the machine comes to have an address from one of the two. */
static bool comes_from(uint32_t one, uint32_t other)
{
    for (uint32_t i = 0; i < LOOKS; i++) {
        if (netclient_status(&status) != 0) {
            return false;
        }
        if (status.from == one || status.from == other) {
            return true;
        }
        (void) forever95_wait_channel(NETWORK, LOOK_MS);
    }

    return false;
}

static bool is(const NetAddress *address, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    const uint8_t wanted[] = {a, b, c, d};

    return address->family == NET_FAMILY_IPV4 && address->length == sizeof(wanted) &&
           memcmp(address->bytes, wanted, sizeof(wanted)) == 0;
}

static bool lent(void)
{
    return comes_from(NET_FROM_LEASE, NET_FROM_LEASE) && is(&status.now.address, 10, 0, 2, 15) &&
           status.now.prefix == 24U;
}

static bool talks(void)
{
    return netservice_receive(TALK_SIZE) && netservice_send(TALK_SIZE);
}

/* Typed in and in use, also in the place of another one that was. */
static bool typed_in(const NetConfiguration *configuration)
{
    if (netclient_configure(NET_FROM_FIXED, configuration) != 0) {
        return false;
    }
    for (uint32_t i = 0; i < LOOKS; i++) {
        if (netclient_status(&status) == 0 && status.from == NET_FROM_FIXED &&
            memcmp(&status.now, configuration, sizeof(*configuration)) == 0) {
            return true;
        }
        (void) forever95_wait_channel(NETWORK, LOOK_MS);
    }

    return false;
}

/* What the machine calls itself towards another one is the address it has now. */
static bool speaks_as(const NetAddress *address)
{
    static const NetAddress service = {
        .family = NET_FAMILY_IPV4, .length = 4, .port = 7, .bytes = {10, 0, 2, 100}};
    static NetSocket stream;
    NetAddress here = {0};
    bool right = netclient_open(&stream, NET_KIND_STREAM) == 0 &&
                 netclient_connect(&stream, &service) == 0 &&
                 netclient_name(&stream, false, &here) == 0 &&
                 memcmp(here.bytes, address->bytes, sizeof(here.bytes)) == 0;

    netclient_close(&stream);

    return right;
}

/* What the machine says of a datagram for another network: 0 when there is a way out of this one.
 */
static uint32_t to_far_away(void)
{
    static const NetAddress far = {
        .family = NET_FAMILY_IPV4, .length = 4, .port = 9, .bytes = {192, 0, 2, 1}};
    static NetSocket datagrams;
    uint32_t error = netclient_open(&datagrams, NET_KIND_DATAGRAM);

    if (error == 0) {
        error = netclient_send(&datagrams, "?", 1, &far);
    }
    netclient_close(&datagrams);

    return error;
}

/* Neither a connection nor a datagram finds a way to where there is none. */
static bool nothing_elsewhere(void)
{
    static const NetAddress elsewhere = {
        .family = NET_FAMILY_IPV4, .length = 4, .port = 7, .bytes = {10, 0, 2, 100}};
    static NetSocket stream;
    static NetSocket datagrams;
    bool right = netclient_open(&stream, NET_KIND_STREAM) == 0 &&
                 netclient_connect(&stream, &elsewhere) == NET_ERROR_UNREACHABLE &&
                 netclient_open(&datagrams, NET_KIND_DATAGRAM) == 0 &&
                 netclient_send(&datagrams, "?", 1, &elsewhere) == NET_ERROR_UNREACHABLE;

    netclient_close(&datagrams);
    netclient_close(&stream);

    return right;
}

static void with_a_server(void)
{
    say("an address lent", lent());
    say("a conversation from it", talks());

    say("one typed in", typed_in(&typed) && speaks_as(&typed.address));
    say("a conversation from that", talks());
    say("a way out", to_far_away() == 0);
    say("another typed in", typed_in(&typed_after) && speaks_as(&typed_after.address));
    say("the way out taken away",
        typed_in(&typed_closed) && to_far_away() == NET_ERROR_UNREACHABLE &&
            speaks_as(&typed_closed.address) && typed_in(&typed) && to_far_away() == 0);

    say("one lent again", netclient_configure(NET_FROM_LEASE, &none) == 0 && lent() &&
                              to_far_away() == NET_ERROR_UNREACHABLE);
    say("a conversation from it again", talks());

    say("none", netclient_configure(NET_FROM_NOWHERE, &none) == 0 &&
                    comes_from(NET_FROM_NOWHERE, NET_FROM_NOWHERE) &&
                    status.now.address.family == 0 && nothing_elsewhere() &&
                    to_far_away() == NET_ERROR_UNREACHABLE);
    say("one of no kind", netclient_configure(NET_FROM_ITSELF, &none) == NET_ERROR_NOT_SUPPORTED);
    say("whether one is to come",
        netclient_network.known.state == NET_STATE_FAILED &&
            netclient_configure(NET_FROM_LEASE, &none) == 0 &&
            netclient_network.known.state == NET_STATE_CONNECTING &&
            netclient_wait(&netclient_network, NET_STATE_CONNECTED | NET_STATE_FAILED) ==
                NET_STATE_CONNECTED &&
            lent());
}

/* A stream from the machine's address to the same one. */
static bool talks_to_itself(void)
{
    static const char words[] = "is anybody there?";
    char heard[sizeof(words)];
    NetAddress here = status.now.address;
    NetAddress peer;
    static NetSocket listening;
    static NetSocket one;
    static NetSocket other;
    uint32_t length = 0;

    here.port = PORT;

    bool right = netclient_open(&listening, NET_KIND_STREAM) == 0 &&
                 netclient_bind(&listening, &here) == 0 && netclient_listen(&listening, 1) == 0 &&
                 netclient_open(&one, NET_KIND_STREAM) == 0 &&
                 netclient_connect(&one, &here) == 0 &&
                 netclient_accept(&listening, &other, &peer) == 0 &&
                 memcmp(peer.bytes, here.bytes, sizeof(peer.bytes)) == 0 &&
                 netclient_send(&one, words, sizeof(words), NULL) == 0 &&
                 netclient_receive(&other, heard, sizeof(heard), &peer, &length) == 0 &&
                 length == sizeof(words) && memcmp(heard, words, sizeof(words)) == 0;

    netclient_close(&one);
    netclient_close(&other);
    netclient_close(&listening);

    return right;
}

static void without_one(void)
{
    const uint8_t *bytes = status.now.address.bytes;

    say("an address of its own", bytes[0] == 169 && bytes[1] == 254 && bytes[2] != 0 &&
                                     bytes[2] != 255 && status.now.prefix == 16U);
    say("in a network without a way out", status.now.gateway.family == 0 && nothing_elsewhere());
    say("a conversation with itself", talks_to_itself());
}

void init(void)
{
    if (!netclient_start((NetRegion *) network_region, NETWORK) ||
        !comes_from(NET_FROM_LEASE, NET_FROM_ITSELF)) {
        say("a network", false);
        return;
    }
    if (status.from == NET_FROM_LEASE) {
        with_a_server();
    } else {
        without_one();
    }
    microkit_dbg_puts("done\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
