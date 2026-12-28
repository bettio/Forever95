/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "dhcp.h"

#include <stddef.h>
#include <string.h>

#include "bytes.h"

#define ETHERTYPE_IP 0x0800U
#define AT_SOURCE 6U
#define AT_ETHERTYPE 12U
#define AT_IP 14U

/* An IPv4 header without options, and one's fields. */
#define IP_HEADER 20U
#define IP_LENGTH 2U
#define IP_FRAGMENT 6U
#define IP_TIME_TO_LIVE 8U
#define IP_PROTOCOL 9U
#define IP_CHECKSUM 10U
#define IP_FROM 12U
#define IP_TO 16U
#define IP_ADDRESSES_SIZE 8U
#define IP_WHOLE 0x4000U
#define IP_MORE_OR_OFFSET 0x3FFFU
#define IP_OFFSET 0x1FFFU
#define EVERYBODY 0xFFFFFFFFU
#define HOPS 64U
#define PROTOCOL_UDP 17U

#define UDP_HEADER 8U
#define UDP_TO 2U
#define UDP_LENGTH 4U
#define UDP_CHECKSUM 6U
#define PORT_OF_SERVERS 67U
#define PORT_OF_CLIENTS 68U

/* The message: BOOTP's fixed part, four bytes that say that options follow, and the options. */
#define MESSAGE_OP 0U
#define MESSAGE_HARDWARE_KIND 1U
#define MESSAGE_HARDWARE_SIZE 2U
#define MESSAGE_TRANSACTION 4U
#define MESSAGE_WAITED 8U
#define MESSAGE_CURRENT 12U
#define MESSAGE_ADDRESS 16U
#define MESSAGE_HARDWARE 28U
#define MESSAGE_SERVER_NAME 44U
#define MESSAGE_FILE 108U
#define MESSAGE_MAGIC 236U
#define MESSAGE_OPTIONS 240U
#define SERVER_NAME_SIZE (MESSAGE_FILE - MESSAGE_SERVER_NAME)
#define FILE_SIZE (MESSAGE_MAGIC - MESSAGE_FILE)
#define QUESTION 1U
#define ANSWER 2U
#define ETHERNET 1U
#define MAGIC 0x63825363U

/* BOOTP's own messages are no shorter, and some of those that pass them on drop one that is. */
#define MESSAGE_SIZE 300U
_Static_assert(AT_IP + IP_HEADER + UDP_HEADER + MESSAGE_SIZE == DHCP_FRAME_SIZE,
               "a question is one frame");

#define OPTION_PAD 0U
#define OPTION_MASK 1U
#define OPTION_ROUTERS 3U
#define OPTION_NAME_SERVERS 6U
#define OPTION_DOMAIN 15U
#define OPTION_WANTED 50U
#define OPTION_LEASE 51U
#define OPTION_OVERLOAD 52U
#define OPTION_KIND 53U
#define OPTION_SERVER 54U
#define OPTION_WISHES 55U
#define OPTION_RENEW 58U
#define OPTION_REBIND 59U
#define OPTION_END 255U
#define OVERLOAD_FILE 1U
#define OVERLOAD_SERVER_NAME 2U

/* What an answer's options are gathered in. */
typedef struct
{
    DhcpAnswer *answer;
    uint32_t overload;
    uint32_t name_servers;
} Options;

/* The sum that IPv4's checksums are the complement of, over more bytes; all ones when they are
 * right. */
static uint32_t add_up(uint32_t sum, const uint8_t *bytes, uint32_t length)
{
    for (uint32_t i = 0; i + 1U < length; i += 2U) {
        sum += bytes_get_16(bytes + i);
    }
    if (length % 2U != 0) {
        sum += (uint32_t) bytes[length - 1U] << 8;
    }
    while (sum >> 16 != 0) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }

    return sum;
}

/* A datagram's, which counts the addresses it goes between too. */
static uint32_t add_up_datagram(const uint8_t *ip, const uint8_t *udp, uint32_t length)
{
    return add_up(add_up(PROTOCOL_UDP + length, ip + IP_FROM, IP_ADDRESSES_SIZE), udp, length);
}

static uint8_t *put_address(uint8_t *at, uint32_t option, uint32_t address)
{
    if (address == 0) {
        return at;
    }
    at[0] = (uint8_t) option;
    at[1] = sizeof(address);
    bytes_put_32(at + 2, address);

    return at + 2U + sizeof(address);
}

static void put_message(uint8_t *message, const DhcpQuestion *question)
{
    static const uint8_t wishes[] = {OPTION_MASK, OPTION_ROUTERS, OPTION_NAME_SERVERS,
                                     OPTION_DOMAIN};
    uint8_t *at = message + MESSAGE_OPTIONS;

    message[MESSAGE_OP] = QUESTION;
    message[MESSAGE_HARDWARE_KIND] = ETHERNET;
    message[MESSAGE_HARDWARE_SIZE] = DHCP_HARDWARE_SIZE;
    bytes_put_32(message + MESSAGE_TRANSACTION, question->transaction);
    bytes_put_16(message + MESSAGE_WAITED, question->waited < 0xFFFFU ? question->waited : 0xFFFFU);
    bytes_put_32(message + MESSAGE_CURRENT, question->current);
    memcpy(message + MESSAGE_HARDWARE, question->hardware, DHCP_HARDWARE_SIZE);
    bytes_put_32(message + MESSAGE_MAGIC, MAGIC);

    at[0] = OPTION_KIND;
    at[1] = 1;
    at[2] = (uint8_t) question->kind;
    at = put_address(at + 3, OPTION_WANTED, question->wanted);
    at = put_address(at, OPTION_SERVER, question->offered_by);
    if (question->kind == DhcpDiscover || question->kind == DhcpRequest) {
        at[0] = OPTION_WISHES;
        at[1] = sizeof(wishes);
        memcpy(at + 2, wishes, sizeof(wishes));
        at += 2U + sizeof(wishes);
    }
    *at = OPTION_END;
}

void dhcp_write(uint8_t frame[DHCP_FRAME_SIZE], const DhcpQuestion *question)
{
    uint8_t *ip = frame + AT_IP;
    uint8_t *udp = ip + IP_HEADER;
    const uint32_t length = UDP_HEADER + MESSAGE_SIZE;

    memset(frame, 0, DHCP_FRAME_SIZE);
    if (question->to != 0) {
        memcpy(frame, question->to_hardware, DHCP_HARDWARE_SIZE);
    } else {
        memset(frame, 0xFF, DHCP_HARDWARE_SIZE);
    }
    memcpy(frame + AT_SOURCE, question->hardware, DHCP_HARDWARE_SIZE);
    bytes_put_16(frame + AT_ETHERTYPE, ETHERTYPE_IP);

    ip[0] = 0x45;
    bytes_put_16(ip + IP_LENGTH, IP_HEADER + length);
    bytes_put_16(ip + IP_FRAGMENT, IP_WHOLE);
    ip[IP_TIME_TO_LIVE] = HOPS;
    ip[IP_PROTOCOL] = PROTOCOL_UDP;
    bytes_put_32(ip + IP_FROM, question->current);
    bytes_put_32(ip + IP_TO, question->to != 0 ? question->to : EVERYBODY);
    bytes_put_16(ip + IP_CHECKSUM, ~add_up(0, ip, IP_HEADER));

    bytes_put_16(udp, PORT_OF_CLIENTS);
    bytes_put_16(udp + UDP_TO, PORT_OF_SERVERS);
    bytes_put_16(udp + UDP_LENGTH, length);
    put_message(udp + UDP_HEADER, question);

    uint32_t sum = add_up_datagram(ip, udp, length);

    /* A checksum of 0 would say that there is none. */
    bytes_put_16(udp + UDP_CHECKSUM, sum != 0xFFFFU ? ~sum : sum);
}

/* The datagram's header in a frame for the port, or NULL. */
static const uint8_t *find_datagram(const uint8_t *frame, uint32_t length)
{
    const uint8_t *ip = frame + AT_IP;

    if (length < AT_IP + IP_HEADER + UDP_HEADER ||
        bytes_get_16(frame + AT_ETHERTYPE) != ETHERTYPE_IP || ip[0] >> 4 != 4 ||
        ip[IP_PROTOCOL] != PROTOCOL_UDP || (bytes_get_16(ip + IP_FRAGMENT) & IP_OFFSET) != 0) {
        return NULL;
    }

    uint32_t header = (ip[0] & 0xFU) * 4U;

    if (header < IP_HEADER || length < AT_IP + header + UDP_HEADER ||
        bytes_get_16(ip + header + UDP_TO) != PORT_OF_CLIENTS) {
        return NULL;
    }

    return ip + header;
}

bool dhcp_is_answer(const uint8_t *frame, uint32_t length)
{
    return find_datagram(frame, length) != NULL;
}

/* Its first four bytes, which are all of it for an option that is one address or number. */
static uint32_t number(const uint8_t *value, uint32_t size)
{
    return size >= sizeof(uint32_t) ? bytes_get_32(value) : 0;
}

static void take_option(Options *options, uint32_t option, const uint8_t *value, uint32_t size)
{
    DhcpAnswer *answer = options->answer;

    switch (option) {
    case OPTION_MASK:
        answer->mask = number(value, size);
        break;
    case OPTION_ROUTERS:
        answer->gateway = number(value, size);
        break;
    case OPTION_NAME_SERVERS:
        for (uint32_t i = 0; i + 4U <= size && options->name_servers < NET_NAME_SERVERS; i += 4U) {
            answer->name_servers[options->name_servers++] = bytes_get_32(value + i);
        }
        break;
    case OPTION_DOMAIN:
        /* An option has fewer bytes than there is room for. */
        memcpy(answer->domain, value, size);
        answer->domain[size] = '\0';
        break;
    case OPTION_LEASE:
        answer->lease = number(value, size);
        break;
    case OPTION_OVERLOAD:
        options->overload = size != 0 ? value[0] : 0;
        break;
    case OPTION_KIND:
        answer->kind = size != 0 ? (dhcp_kind_t) value[0] : DhcpNone;
        break;
    case OPTION_SERVER:
        answer->server = number(value, size);
        break;
    case OPTION_RENEW:
        answer->renew_after = number(value, size);
        break;
    case OPTION_REBIND:
        answer->rebind_after = number(value, size);
        break;
    default:
        break;
    }
}

/* False when an option reaches past the field's end. */
static bool take_options(Options *options, const uint8_t *field, uint32_t length)
{
    uint32_t at = 0;

    while (at < length && field[at] != OPTION_END) {
        uint32_t option = field[at++];

        if (option == OPTION_PAD) {
            continue;
        }
        if (at == length || field[at] > length - at - 1U) {
            return false;
        }

        uint32_t size = field[at++];

        take_option(options, option, field + at, size);
        at += size;
    }

    return true;
}

bool dhcp_read(const uint8_t *frame, uint32_t length, const uint8_t hardware[DHCP_HARDWARE_SIZE],
               DhcpAnswer *out)
{
    const uint8_t *ip = frame + AT_IP;
    const uint8_t *udp = find_datagram(frame, length);

    if (udp == NULL) {
        return false;
    }

    /* What a header says of lengths is held to what came. */
    uint32_t header = (uint32_t) (udp - ip);
    uint32_t whole = bytes_get_16(ip + IP_LENGTH);
    uint32_t size = bytes_get_16(udp + UDP_LENGTH);

    if (whole > length - AT_IP || whole < header || size > whole - header ||
        size < UDP_HEADER + MESSAGE_OPTIONS ||
        (bytes_get_16(ip + IP_FRAGMENT) & IP_MORE_OR_OFFSET) != 0 ||
        add_up(0, ip, header) != 0xFFFFU ||
        (bytes_get_16(udp + UDP_CHECKSUM) != 0 && add_up_datagram(ip, udp, size) != 0xFFFFU)) {
        return false;
    }

    const uint8_t *message = udp + UDP_HEADER;

    if (message[MESSAGE_OP] != ANSWER || message[MESSAGE_HARDWARE_KIND] != ETHERNET ||
        message[MESSAGE_HARDWARE_SIZE] != DHCP_HARDWARE_SIZE ||
        memcmp(message + MESSAGE_HARDWARE, hardware, DHCP_HARDWARE_SIZE) != 0 ||
        bytes_get_32(message + MESSAGE_MAGIC) != MAGIC) {
        return false;
    }

    Options options = {.answer = out};

    memset(out, 0, sizeof(*out));
    out->transaction = bytes_get_32(message + MESSAGE_TRANSACTION);
    out->address = bytes_get_32(message + MESSAGE_ADDRESS);
    memcpy(out->server_hardware, frame + AT_SOURCE, DHCP_HARDWARE_SIZE);

    /* Options that found no room among the others may be in the two fields before them. */
    return take_options(&options, message + MESSAGE_OPTIONS, size - UDP_HEADER - MESSAGE_OPTIONS) &&
           ((options.overload & OVERLOAD_FILE) == 0 ||
            take_options(&options, message + MESSAGE_FILE, FILE_SIZE)) &&
           ((options.overload & OVERLOAD_SERVER_NAME) == 0 ||
            take_options(&options, message + MESSAGE_SERVER_NAME, SERVER_NAME_SIZE));
}
