/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process that looks names up (ADR-701), on the small
 * network the tests' peer is (tools/net_peer.py): it has two name servers, of
 * which the first is silent about one name and fails at another, and somebody
 * who forges an answer to each question.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "netclient.h"

#define NETWORK 0U
#define AT_ONCE 6U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

static NetFound found;

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

static bool is(const NetAddress *address, uint8_t a, uint8_t b, uint8_t c, uint8_t d)
{
    const uint8_t wanted[] = {a, b, c, d};

    return address->family == NET_FAMILY_IPV4 && address->length == sizeof(wanted) &&
           memcmp(address->bytes, wanted, sizeof(wanted)) == 0;
}

/* Whether the machine is on the peer's network, with all that it is given there. */
static bool on_network(void)
{
    NetStatus status;

    return netclient_status(&status) == 0 &&
           netclient_wait(&netclient_network, NET_STATE_CONNECTED) != 0 &&
           netclient_status(&status) == 0 && is(&status.now.address, 10, 9, 0, 15) &&
           is(&status.now.gateway, 10, 9, 0, 1) && is(&status.now.name_servers[0], 10, 9, 0, 1) &&
           is(&status.now.name_servers[1], 10, 9, 0, 2) &&
           strcmp(status.now.domain, "test.example") == 0;
}

/* What comes of a name, 0 with found filled in. */
static uint32_t look_up(const char *name)
{
    static NetSocket lookup;
    uint32_t error = netclient_look_up(&lookup, name, NULL);

    if (error == 0) {
        error = netclient_found(&lookup, &found);
        netclient_close(&lookup);
    }

    return error;
}

/* Found under its own name, with the one asked for beside it when that is another. */
static bool has(const char *name, const char *own, uint32_t count, uint8_t last)
{
    return look_up(name) == 0 && strcmp(found.name, own) == 0 &&
           strcmp(found.alias, strcmp(name, own) != 0 ? name : "") == 0 && found.count == count &&
           is(&found.addresses[0], 192, 0, 2, last);
}

static bool backwards(void)
{
    static const NetAddress router = {
        .family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 9, 0, 1}};
    static NetSocket lookup;
    bool right = netclient_look_up(&lookup, NULL, &router) == 0 &&
                 netclient_found(&lookup, &found) == 0 &&
                 strcmp(found.name, "router.test.example") == 0;

    netclient_close(&lookup);

    return right;
}

/* Several at once, the slow ones among them, and one given up before its answer. */
static bool at_once(void)
{
    static const char *const names[AT_ONCE] = {"silent",    "www",  "nobody",
                                               "localhost", "mail", "host.test.example"};
    static const uint32_t errors[AT_ONCE] = {0, 0, NET_ERROR_NO_SUCH_NAME, 0, NET_ERROR_NO_ADDRESS,
                                             0};
    static const uint8_t last[AT_ONCE] = {9, 7, 0, 1, 0, 7};
    static NetSocket lookups[AT_ONCE];
    static NetSocket given_up;
    bool right = netclient_look_up(&given_up, "silent", NULL) == 0;

    for (uint32_t i = 0; i < AT_ONCE; i++) {
        right = right && netclient_look_up(&lookups[i], names[i], NULL) == 0;
    }
    netclient_close(&given_up);
    for (uint32_t i = AT_ONCE; i-- != 0;) {
        right = right && netclient_found(&lookups[i], &found) == errors[i] &&
                (errors[i] != 0 || found.addresses[0].bytes[3] == last[i]);
        netclient_close(&lookups[i]);
    }

    return right;
}

void init(void)
{
    if (!netclient_start((NetRegion *) network_region, NETWORK)) {
        say("a network", false);
        return;
    }
    say("a network with name servers", on_network());
    say("a name", has("host.test.example", "host.test.example", 2, 7));
    say("one for another", has("www.test.example", "host.test.example", 2, 7));
    say("one of this network", look_up("printer") == 0 && found.count == 1 &&
                                   is(&found.addresses[0], 10, 9, 0, 30) &&
                                   strcmp(found.name, "printer.test.example") == 0);
    say("one there is not", look_up("nobody.test.example") == NET_ERROR_NO_SUCH_NAME);
    say("one with no address", look_up("mail.test.example") == NET_ERROR_NO_ADDRESS);
    say("what is no name", look_up("no name") == NET_ERROR_NO_SUCH_NAME);
    say("one the first server fails at", has("broken.test.example", "broken.test.example", 1, 10));
    say("one it is silent about", has("silent.test.example", "silent.test.example", 1, 9));
    say("the name of an address", backwards());
    say("several at once", at_once());
    say("and none is left behind", has("host.test.example", "host.test.example", 2, 7));
    microkit_dbg_puts("done\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
