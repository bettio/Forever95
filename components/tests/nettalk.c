/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network process that gives the machine an address and talks
 * to another one (ADR-699): to the service QEMU's own network has for the
 * tests (tools/net_service.py), as many bytes in each direction as it is told
 * (.talk_config), each held to its place.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "netclient.h"
#include "test_print.h"

#define NETWORK 0U
#define SERVICE_PORT 7U
#define SEED 41U
#define PIECE_SIZE 8192U

/* Where the region is, written there by the start list. */
uintptr_t network_region;

/* How many bytes go each way, in decimal; a test's own when its start list has the section. */
__attribute__((section(".talk_config"))) volatile char talk_size[8] = "300000";

static uint8_t bytes[PIECE_SIZE];

static const NetConfiguration machine = {
    .address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 15}},
    .prefix = 24,
    .gateway = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 2, 2}},
};
static const NetAddress service = {
    .family = NET_FAMILY_IPV4, .length = 4, .port = SERVICE_PORT, .bytes = {10, 0, 2, 100}};

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

/* The service's own rule. */
static uint8_t byte_at(uint32_t place)
{
    return (uint8_t) (place * 13U + place / 253U + SEED);
}

static uint32_t size_wanted(void)
{
    uint32_t size = 0;

    for (uint32_t i = 0; i < sizeof(talk_size) && talk_size[i] >= '0' && talk_size[i] <= '9'; i++) {
        size = size * 10U + (uint32_t) (talk_size[i] - '0');
    }

    return size;
}

/* A connection, and what it is asked for: "WHAT SIZE 41". */
static bool ask(NetSocket *socket, const char *what, uint32_t size)
{
    /* Filled from its end. */
    char line[40] = {[sizeof(line) - 5U] = ' ', '4', '1', '\n', '\0'};
    uint32_t first = sizeof(line) - 5U;

    do {
        line[--first] = (char) ('0' + size % 10U);
        size /= 10U;
    } while (size != 0);
    first -= strlen(what);
    memcpy(line + first, what, strlen(what));

    uint32_t error = netclient_open(socket, NET_KIND_STREAM);

    if (error == 0) {
        error = netclient_connect(socket, &service);
    }
    if (error != 0) {
        microkit_dbg_puts("no connection, error ");
        test_print_number(error);
        microkit_dbg_puts("\n");
        return false;
    }

    return netclient_send(socket, line + first, strlen(line + first), NULL) == 0;
}

/* Told once a quarter is through, for a test that does something in the middle. */
static void say_quarter(uint32_t place, uint32_t length, uint32_t size, const char *what)
{
    if (place < size / 4U && place + length >= size / 4U) {
        microkit_dbg_puts("a quarter ");
        microkit_dbg_puts(what);
        microkit_dbg_puts("\n");
    }
}

static bool receive_all(NetSocket *socket, uint32_t size)
{
    NetAddress from;
    uint32_t length;

    for (uint32_t place = 0; place < size; place += length) {
        if (netclient_receive(socket, bytes, size - place < PIECE_SIZE ? size - place : PIECE_SIZE,
                              &from, &length) != 0 ||
            length == 0) {
            return false;
        }
        for (uint32_t i = 0; i < length; i++) {
            if (bytes[i] != byte_at(place + i)) {
                return false;
            }
        }
        say_quarter(place, length, size, "received");
    }

    return true;
}

static bool send_all(NetSocket *socket, uint32_t size)
{
    for (uint32_t place = 0; place < size; place += PIECE_SIZE) {
        uint32_t length = size - place < PIECE_SIZE ? size - place : PIECE_SIZE;

        for (uint32_t i = 0; i < length; i++) {
            bytes[i] = byte_at(place + i);
        }
        if (netclient_send(socket, bytes, length, NULL) != 0) {
            return false;
        }
        say_quarter(place, length, size, "sent");
    }

    return true;
}

/* The service's word on what it got, and then the end. */
static bool approved(NetSocket *socket)
{
    static const char right[] = "right\n";
    NetAddress from;
    uint32_t length = 0;
    uint32_t got = 0;

    do {
        if (netclient_receive(socket, bytes + got, PIECE_SIZE - got, &from, &length) != 0) {
            return false;
        }
        got += length;
    } while (length != 0);

    return got == sizeof(right) - 1U && memcmp(bytes, right, got) == 0;
}

void init(void)
{
    static NetSocket socket;
    NetStatus status;
    uint32_t size = size_wanted();

    if (!netclient_start((NetRegion *) network_region, NETWORK) || netclient_status(&status) != 0 ||
        status.card != 1U) {
        say("a network", false);
        return;
    }
    say("an address", netclient_configure(NET_FROM_FIXED, &machine) == 0 &&
                          netclient_wait(&netclient_network, NET_STATE_CONNECTED) != 0 &&
                          netclient_status(&status) == 0 && status.from == NET_FROM_FIXED &&
                          memcmp(&status.now, &machine, sizeof(machine)) == 0);

    say("bytes received", ask(&socket, "send ", size) && receive_all(&socket, size));
    netclient_close(&socket);
    say("bytes sent", ask(&socket, "take ", size) && send_all(&socket, size) && approved(&socket));
    netclient_close(&socket);

    netclient_status(&status);
    microkit_dbg_puts(status.frames_lost == 0 ? "no frame lost here\n" : "frames lost here\n");
    microkit_dbg_puts("done, the network process's start ");
    test_print_number(netclient_server_starts());
    microkit_dbg_puts(", the driver's ");
    test_print_number(status.driver_starts);
    microkit_dbg_puts("\n");
}

void notified(microkit_channel ch)
{
    (void) ch;
}
