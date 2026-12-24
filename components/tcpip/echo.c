/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "echo.h"

#include <string.h>

#include "bytes.h"
#include "netbsd/host.h"
#include "stack.h"

#define PROTOCOL_ICMP 1U

/* An IPv4 header without options, and where it has what. */
#define IP_HEADER 20U
#define IP_VERSION_AND_WORDS 0x45U
#define AT_SERVICE 1U
#define AT_LENGTH 2U
#define AT_PIECES 6U
#define AT_STEPS 8U
#define AT_PROTOCOL 9U
#define AT_SOURCE 12U
#define AT_DESTINATION 16U
#define IP_ADDRESS_SIZE 4U
#define NO_PIECES 0x4000U
/* As NetBSD has every other packet go. */
#define USUAL_STEPS 64U
#define PACKET_LARGEST 0xFFFFU

/* An ICMP message's header. A request's own number is what it has for an identifier and a sequence.
 */
#define ICMP_HEADER 8U
#define ICMP_REQUEST 8U
#define AT_CHECKSUM 2U
#define AT_NUMBER 4U
#define NUMBER_SIZE 4U

/*
 * As much of a packet as says whose answer it is: at most two IPv4 headers with
 * all the options there can be, and two of ICMP's.
 */
#define LOOK_SIZE (2U * (60U + ICMP_HEADER))

struct Echo
{
    StackSocket *socket;
    /* Nobody can foresee it, and so make up an answer. */
    uint8_t number[NUMBER_SIZE];
    /* The answer is the next thing the socket has. */
    bool answered;
};

static uint32_t checksum(const uint8_t *bytes, uint32_t length)
{
    uint32_t sum = 0;

    for (uint32_t i = 0; i + 1U < length; i += 2U) {
        sum += bytes_get_16(bytes + i);
    }
    if (length % 2U != 0) {
        sum += (uint32_t) bytes[length - 1U] << 8;
    }
    while (sum >> 16 != 0) {
        sum = (sum & 0xFFFFU) + (sum >> 16);
    }

    return ~sum & 0xFFFFU;
}

/* The stack puts in the header what depends on the way: this machine's address, and the checksum.
 */
static void write_request(uint8_t *packet, const Echo *echo, const NetAddress *to,
                          const EchoWay *way, const uint8_t *bytes, uint32_t length)
{
    uint8_t *message = packet + IP_HEADER;

    memset(packet, 0, IP_HEADER + ICMP_HEADER);
    packet[0] = IP_VERSION_AND_WORDS;
    packet[AT_SERVICE] = way->service;
    bytes_put_16(packet + AT_LENGTH, IP_HEADER + ICMP_HEADER + length);
    bytes_put_16(packet + AT_PIECES, way->whole ? NO_PIECES : 0);
    packet[AT_STEPS] = way->steps != 0 ? way->steps : USUAL_STEPS;
    packet[AT_PROTOCOL] = PROTOCOL_ICMP;
    memcpy(packet + AT_DESTINATION, to->bytes, IP_ADDRESS_SIZE);
    message[0] = ICMP_REQUEST;
    memcpy(message + AT_NUMBER, echo->number, NUMBER_SIZE);
    memcpy(message + ICMP_HEADER, bytes, length);
    bytes_put_16(message + AT_CHECKSUM, checksum(message, ICMP_HEADER + length));
}

uint32_t echo_start(const NetAddress *to, const EchoWay *way, const uint8_t *bytes, uint32_t length,
                    void *owner, Echo **out)
{
    if (to->family != NET_FAMILY_IPV4) {
        return NET_ERROR_FAMILY;
    }
    if (length > PACKET_LARGEST - IP_HEADER - ICMP_HEADER) {
        return NET_ERROR_MESSAGE_SIZE;
    }

    uint32_t size = IP_HEADER + ICMP_HEADER + length;
    Echo *made = stack_take(sizeof(*made));
    uint8_t *packet = made != NULL ? stack_take(size) : NULL;
    uint32_t sent;

    if (packet == NULL) {
        if (made != NULL) {
            stack_give(made);
        }
        return NET_ERROR_NO_BUFFERS;
    }
    *made = (Echo) {.socket = NULL};
    host_random(made->number, NUMBER_SIZE);
    write_request(packet, made, to, way, bytes, length);

    uint32_t error = stack_open(NET_FAMILY_IPV4, NET_KIND_RAW, PROTOCOL_ICMP, owner, &made->socket);

    if (error == 0) {
        error = stack_send(made->socket, packet, size, 0, to, &sent);
    }
    stack_give(packet);
    if (error != 0) {
        echo_end(made);
        return error == NET_ERROR_WOULD_BLOCK ? NET_ERROR_NO_BUFFERS : error;
    }
    *out = made;

    return 0;
}

/* Where the ICMP message begins that is in a packet, or 0 where its header is not all there. */
static uint32_t message_in(const uint8_t *packet, uint32_t length)
{
    uint32_t at = length >= IP_HEADER ? (packet[0] & 0x0FU) * 4U : 0;

    return at >= IP_HEADER && packet[AT_PROTOCOL] == PROTOCOL_ICMP && length >= at + ICMP_HEADER
               ? at
               : 0;
}

/*
 * The reply has the request's number. Who could not pass the request on, or had
 * nobody to give it to, sends back how it began. When it is this machine itself
 * that says so, it did not find the next one on the way, and that is no answer:
 * Windows 95 goes on waiting (Q114ICM).
 */
static bool is_answer(const Echo *echo, const uint8_t *packet, uint32_t length)
{
    uint32_t at = message_in(packet, length);
    const uint8_t *message = packet + at;

    if (at == 0) {
        return false;
    }
    if (message[0] == NET_ECHO_REPLY) {
        return memcmp(message + AT_NUMBER, echo->number, NUMBER_SIZE) == 0;
    }
    if ((message[0] != NET_ECHO_UNREACHABLE && message[0] != NET_ECHO_EXPIRED &&
         message[0] != NET_ECHO_BAD_HEADER) ||
        memcmp(packet + AT_SOURCE, packet + AT_DESTINATION, IP_ADDRESS_SIZE) == 0) {
        return false;
    }

    const uint8_t *told = message + ICMP_HEADER;
    uint32_t request = message_in(told, length - at - ICMP_HEADER);

    return request != 0 && told[request] == ICMP_REQUEST &&
           memcmp(told + request + AT_NUMBER, echo->number, NUMBER_SIZE) == 0;
}

bool echo_answered(Echo *echo)
{
    uint8_t start[LOOK_SIZE];
    NetAddress from;
    uint32_t length;

    while (!echo->answered) {
        uint32_t flags = NET_FLAG_PEEK;

        if (stack_receive(echo->socket, start, sizeof(start), &flags, &from, &length) != 0) {
            return false;
        }
        echo->answered = is_answer(echo, start, length);
        if (!echo->answered) {
            flags = 0;
            (void) stack_receive(echo->socket, start, sizeof(start), &flags, &from, &length);
        }
    }

    return true;
}

uint32_t echo_take(Echo *echo, uint8_t *bytes, uint32_t size, NetAddress *from,
                   uint32_t results[NET_RESULTS])
{
    StackState state;
    uint32_t flags = 0;
    uint32_t length;

    if (!echo_answered(echo)) {
        return NET_ERROR_WOULD_BLOCK;
    }
    stack_state(echo->socket, &state);

    uint8_t *packet = stack_take(state.waiting);

    if (packet == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }
    echo->answered = false;

    uint32_t error = stack_receive(echo->socket, packet, state.waiting, &flags, from, &length);

    if (error == 0) {
        const uint8_t *message = packet + message_in(packet, length);
        const uint8_t *came = message + ICMP_HEADER;
        uint32_t count = message[0] == NET_ECHO_REPLY ? (uint32_t) (packet + length - came) : 0;

        results[0] = count < size ? count : size;
        results[1] =
            bytes_get_16(message) << 16 | (uint32_t) packet[AT_SERVICE] << 8 | packet[AT_STEPS];
        memcpy(bytes, came, results[0]);
    }
    stack_give(packet);

    return error;
}

void echo_end(Echo *echo)
{
    if (echo->socket != NULL) {
        stack_close(echo->socket, false);
    }
    stack_give(echo);
}
