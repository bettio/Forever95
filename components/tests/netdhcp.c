/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * A client of the network card's driver that asks its network for an address
 * (ADR-692), by hand: one DHCP DISCOVER in a UDP datagram, and the OFFER that
 * answers it (RFC 2131). It is the first exchange a machine has with a
 * network, and needs nothing known of it.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "microkit.h"
#include "netkit.h"
#include "test_print.h"

#define ANSWER_MS 5000U

#define ETHERTYPE_IP 0x0800U
#define AT_ETHERTYPE 12U
#define AT_IP NET_FRAME_HEADER
#define IP_HEADER 20U
#define IP_UDP 17U
#define AT_UDP (AT_IP + IP_HEADER)
#define UDP_HEADER 8U
#define PORT_SERVER 67U
#define PORT_CLIENT 68U

/* The message itself: BOOTP's fixed part, DHCP's four magic bytes, its options. */
#define AT_MESSAGE (AT_UDP + UDP_HEADER)
#define AT_TRANSACTION (AT_MESSAGE + 4U)
#define AT_FLAGS (AT_MESSAGE + 10U)
#define AT_OFFERED (AT_MESSAGE + 16U)
#define AT_CLIENT (AT_MESSAGE + 28U)
#define AT_MAGIC (AT_MESSAGE + 236U)
#define AT_OPTIONS (AT_MAGIC + 4U)
#define MAGIC 0x63825363U
#define TRANSACTION 0x46393545U
#define REQUEST 1U
#define REPLY 2U
#define ETHERNET 1U
#define ANSWER_BY_BROADCAST 0x8000U

#define OPTION_KIND 53U
#define OPTION_SERVER 54U
#define OPTION_END 255U
#define KIND_DISCOVER 1U
#define KIND_OFFER 2U
#define DISCOVER_LENGTH (AT_OPTIONS + 4U)

static void put(uint8_t *at, uint32_t value, uint32_t bytes)
{
    for (uint32_t i = 0; i < bytes; i++) {
        at[i] = (uint8_t) (value >> (8U * (bytes - 1U - i)));
    }
}

static uint32_t get(const uint8_t *at, uint32_t bytes)
{
    uint32_t value = 0;

    for (uint32_t i = 0; i < bytes; i++) {
        value = value << 8 | at[i];
    }

    return value;
}

/* The checksum of an IP header whose own field is still 0. */
static uint32_t header_checksum(const uint8_t *header)
{
    uint32_t sum = 0;

    for (uint32_t i = 0; i < IP_HEADER; i += 2U) {
        sum += get(header + i, 2);
    }
    while (sum >> 16 != 0) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }

    return ~sum & 0xFFFFU;
}

static void say_address(const char *what, const uint8_t *address)
{
    microkit_dbg_puts(what);
    for (uint32_t i = 0; i < 4U; i++) {
        if (i != 0) {
            microkit_dbg_putc('.');
        }
        test_print_number(address[i]);
    }
}

static void send_discover(void)
{
    uint8_t *frame = netkit_buffer();

    memset(frame, 0, DISCOVER_LENGTH);
    memset(frame, 0xFF, NET_ADDRESS_SIZE);
    memcpy(frame + NET_ADDRESS_SIZE, netkit_info->address, NET_ADDRESS_SIZE);
    put(frame + AT_ETHERTYPE, ETHERTYPE_IP, 2);

    uint8_t *ip = frame + AT_IP;

    /* Version 4 with a header of five words, 64 hops, from no address to every one. */
    ip[0] = 0x45;
    put(ip + 2, DISCOVER_LENGTH - AT_IP, 2);
    ip[8] = 64;
    ip[9] = IP_UDP;
    memset(ip + 16, 0xFF, 4);
    put(ip + 10, header_checksum(ip), 2);

    /* A checksum of 0 says that there is none, which UDP allows here. */
    put(frame + AT_UDP, PORT_CLIENT, 2);
    put(frame + AT_UDP + 2, PORT_SERVER, 2);
    put(frame + AT_UDP + 4, DISCOVER_LENGTH - AT_UDP, 2);

    frame[AT_MESSAGE] = REQUEST;
    frame[AT_MESSAGE + 1] = ETHERNET;
    frame[AT_MESSAGE + 2] = NET_ADDRESS_SIZE;
    put(frame + AT_TRANSACTION, TRANSACTION, 4);
    put(frame + AT_FLAGS, ANSWER_BY_BROADCAST, 2);
    memcpy(frame + AT_CLIENT, netkit_info->address, NET_ADDRESS_SIZE);
    put(frame + AT_MAGIC, MAGIC, 4);
    frame[AT_OPTIONS] = OPTION_KIND;
    frame[AT_OPTIONS + 1] = 1;
    frame[AT_OPTIONS + 2] = KIND_DISCOVER;
    frame[AT_OPTIONS + 3] = OPTION_END;

    netkit_send(frame, DISCOVER_LENGTH);
}

/* An option's value, or NULL when the message has no such one. */
static const uint8_t *option(const uint8_t *frame, uint32_t length, uint32_t wanted)
{
    uint32_t at = AT_OPTIONS;

    while (at + 1U < length && frame[at] != OPTION_END) {
        /* A 0 pads, with no length after it. */
        if (frame[at] == 0) {
            at++;
            continue;
        }
        if (at + 2U + frame[at + 1U] > length) {
            break;
        }
        if (frame[at] == wanted) {
            return frame + at + 2U;
        }
        at += 2U + frame[at + 1U];
    }

    return NULL;
}

/* Says what an answer to the DISCOVER offers; false for any other frame. */
static bool take_offer(const uint8_t *frame, uint32_t length)
{
    if (length <= AT_OPTIONS || get(frame + AT_ETHERTYPE, 2) != ETHERTYPE_IP ||
        frame[AT_IP + 9U] != IP_UDP || get(frame + AT_UDP + 2U, 2) != PORT_CLIENT ||
        frame[AT_MESSAGE] != REPLY || get(frame + AT_TRANSACTION, 4) != TRANSACTION) {
        return false;
    }

    const uint8_t *kind = option(frame, length, OPTION_KIND);
    const uint8_t *server = option(frame, length, OPTION_SERVER);

    if (kind == NULL || *kind != KIND_OFFER || server == NULL) {
        return false;
    }
    say_address("offered ", frame + AT_OFFERED);
    say_address(" by ", server);
    microkit_dbg_puts("\n");

    return true;
}

void init(void)
{
    bool offered = false;

    if (!netkit_open()) {
        return;
    }

    send_discover();
    while (!offered) {
        uint32_t length;
        const uint8_t *frame = netkit_receive(&length, ANSWER_MS);

        if (frame == NULL) {
            microkit_dbg_puts("no offer came\n");
            return;
        }
        offered = take_offer(frame, length);
        netkit_done(frame);
    }
}

void notified(microkit_channel ch)
{
    (void) ch;
}
