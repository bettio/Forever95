/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "netservice.h"

#include <stddef.h>
#include <string.h>

#include "microkit.h"
#include "netclient.h"
#include "test_print.h"

#define SEED 41U
#define PIECE_SIZE 8192U

static const NetAddress service = {
    .family = NET_FAMILY_IPV4, .length = 4, .port = 7, .bytes = {10, 0, 2, 100}};

static uint8_t bytes[PIECE_SIZE];
static NetSocket socket;

/* The service's own rule. */
static uint8_t byte_at(uint32_t place)
{
    return (uint8_t) (place * 13U + place / 253U + SEED);
}

/* A connection, and what it is asked for: "WHAT SIZE 41". */
static bool ask(const char *what, uint32_t size)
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

    uint32_t error = netclient_open(&socket, NET_KIND_STREAM);

    if (error == 0) {
        error = netclient_connect(&socket, &service);
    }
    if (error != 0) {
        microkit_dbg_puts("no connection, error ");
        test_print_number(error);
        microkit_dbg_puts("\n");
        return false;
    }

    return netclient_send(&socket, line + first, strlen(line + first), NULL) == 0;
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

static bool receive_all(uint32_t size)
{
    NetAddress from;
    uint32_t length;

    for (uint32_t place = 0; place < size; place += length) {
        if (netclient_receive(&socket, bytes, size - place < PIECE_SIZE ? size - place : PIECE_SIZE,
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

static bool send_all(uint32_t size)
{
    for (uint32_t place = 0; place < size; place += PIECE_SIZE) {
        uint32_t length = size - place < PIECE_SIZE ? size - place : PIECE_SIZE;

        for (uint32_t i = 0; i < length; i++) {
            bytes[i] = byte_at(place + i);
        }
        if (netclient_send(&socket, bytes, length, NULL) != 0) {
            return false;
        }
        say_quarter(place, length, size, "sent");
    }

    return true;
}

/* The service's word on what it got, and then the end. */
static bool approved(void)
{
    static const char right[] = "right\n";
    NetAddress from;
    uint32_t length = 0;
    uint32_t got = 0;

    do {
        if (netclient_receive(&socket, bytes + got, PIECE_SIZE - got, &from, &length) != 0) {
            return false;
        }
        got += length;
    } while (length != 0);

    return got == sizeof(right) - 1U && memcmp(bytes, right, got) == 0;
}

bool netservice_receive(uint32_t size)
{
    bool right = ask("send ", size) && receive_all(size);

    netclient_close(&socket);

    return right;
}

bool netservice_send(uint32_t size)
{
    bool right = ask("take ", size) && send_all(size) && approved();

    netclient_close(&socket);

    return right;
}
