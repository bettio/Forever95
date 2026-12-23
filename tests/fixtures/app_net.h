/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is Windows program code, not kernel code. It is built by
 * a different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 *
 * The network as WSOCK32.DLL asks the kernel for it (private call 0xF0E0,
 * ADR-702 and 703), for the fixtures that test the kernel's side alone. None of
 * these waits: net_until() asks again and again. app_support.h goes before it.
 */

#ifndef APP_NET_H
#define APP_NET_H

#include "forever95/net_call.h"

__declspec(dllimport) void __stdcall Sleep(unsigned long dwMilliseconds);

/* How long something that has to come may take: longer than any host makes it. */
#define NET_PATIENCE_MS 10000UL
#define NET_STEP_MS 10UL

#define LOOPBACK 0x0100007FUL

static int net_stack_balanced = 1;

static uint32_t net_call(uint32_t call, void *at)
{
    unsigned long before = app_stack_pointer();
    uint32_t id = NET_CALL;

    __asm__ __volatile__("int $0x30" : "+a"(id) : "c"(call), "d"(at) : "memory");
    net_stack_balanced = net_stack_balanced && app_stack_pointer() == before;

    return id;
}

/* The same request until it is answered with something other than "not yet". */
static uint32_t net_until(NetAsk *ask)
{
    unsigned long waited = 0;

    for (;;) {
        NetAsk one = *ask;
        uint32_t error = net_call(NET_CALL_ASK, &one);

        if (error != NET_ERROR_WOULD_BLOCK || waited >= NET_PATIENCE_MS) {
            *ask = one;
            return error;
        }
        Sleep(NET_STEP_MS);
        waited += NET_STEP_MS;
    }
}

static NetAddress net_address(uint32_t bytes, uint16_t port)
{
    NetAddress address = {.family = NET_FAMILY_IPV4, .length = 4, .port = port};

    for (uint32_t i = 0; i < 4U; i++) {
        address.bytes[i] = (uint8_t) (bytes >> (8U * i));
    }

    return address;
}

/* A new socket, or 0. */
static uint32_t net_open(uint32_t kind)
{
    NetAsk ask = {.op = NET_OP_OPEN, .arguments = {NET_FAMILY_IPV4, kind, 0}};

    return net_call(NET_CALL_ASK, &ask) == 0 ? ask.results[0] : 0;
}

static uint32_t net_ask(uint32_t op, uint32_t socket, uint32_t argument)
{
    NetAsk ask = {.op = op, .socket = socket, .arguments = {argument, 0, 0}};

    return net_call(NET_CALL_ASK, &ask);
}

static uint32_t net_ask_address(uint32_t op, uint32_t socket, NetAddress address)
{
    NetAsk ask = {.op = op, .socket = socket, .address = address};

    return net_call(NET_CALL_ASK, &ask);
}

static uint32_t net_set(uint32_t socket, net_option_t option, uint32_t value)
{
    NetAsk ask = {.op = NET_OP_SET_OPTION, .socket = socket, .arguments = {option, value, 0}};

    return net_call(NET_CALL_ASK, &ask);
}

/* The port a socket has here, or 0. */
static uint16_t net_port(uint32_t socket)
{
    NetAsk ask = {.op = NET_OP_NAME, .socket = socket};

    return net_call(NET_CALL_ASK, &ask) == 0 ? ask.address.port : 0;
}

/* A stream that listens on a port of its own at 127.0.0.1, or 0. */
static uint32_t net_listen(uint32_t backlog, uint16_t *port)
{
    uint32_t socket = net_open(NET_KIND_STREAM);

    if (socket == 0 || net_ask_address(NET_OP_BIND, socket, net_address(LOOPBACK, 0)) != 0 ||
        net_ask(NET_OP_LISTEN, socket, backlog) != 0) {
        return 0;
    }
    *port = net_port(socket);

    return *port != 0 ? socket : 0;
}

static uint32_t net_accept(uint32_t listening)
{
    NetAsk ask = {.op = NET_OP_ACCEPT, .socket = listening};

    return net_until(&ask) == 0 ? ask.results[0] : 0;
}

/* Until the socket has one of the states, which come back, or 0. */
static uint32_t net_state(uint32_t socket, uint32_t states)
{
    for (unsigned long waited = 0; waited < NET_PATIENCE_MS; waited += NET_STEP_MS) {
        NetAsk ask = {.op = NET_OP_STATE, .socket = socket};

        if (net_call(NET_CALL_ASK, &ask) != 0) {
            return 0;
        }
        if ((ask.report.state & states) != 0) {
            return ask.report.state;
        }
        Sleep(NET_STEP_MS);
    }

    return 0;
}

/* The states wanted that a socket comes to have within some milliseconds, or 0; an error in *error. */
static uint32_t net_wait(uint32_t socket, uint32_t states, uint32_t milliseconds, uint32_t *error)
{
    NetWaited waited = {.socket = socket, .states = states};
    NetWait wait = {.waited = (uint32_t) &waited, .count = 1, .milliseconds = milliseconds};

    *error = net_call(NET_CALL_WAIT, &wait);

    return *error == 0 && wait.ready == 1 ? waited.found & states : 0;
}

/* A connection of two sockets, whose small pieces are not kept back for company. */
static int net_pair(uint32_t *from, uint32_t *to)
{
    uint16_t port;
    uint32_t listening = net_listen(5, &port);

    *from = net_open(NET_KIND_STREAM);

    uint32_t error = net_ask_address(NET_OP_CONNECT, *from, net_address(LOOPBACK, port));

    *to = net_accept(listening);
    net_ask(NET_OP_CLOSE, listening, 0);

    return (error == 0 || error == NET_ERROR_IN_PROGRESS) && *to != 0 &&
           (net_state(*from, NET_STATE_CONNECTED) & NET_STATE_CONNECTED) != 0 &&
           net_set(*from, NetOptionNoDelay, 1) == 0 && net_set(*to, NetOptionNoDelay, 1) == 0;
}

static uint32_t net_send(uint32_t socket, const void *bytes, uint32_t length, uint32_t *sent)
{
    NetAsk ask = {
        .op = NET_OP_SEND, .socket = socket, .data = (uint32_t) bytes, .length = length};
    uint32_t error = net_until(&ask);

    *sent = ask.results[0];

    return error;
}

static uint32_t net_receive(uint32_t socket, void *bytes, uint32_t length, uint32_t *received)
{
    NetAsk ask = {
        .op = NET_OP_RECEIVE, .socket = socket, .data = (uint32_t) bytes, .length = length};
    uint32_t error = net_until(&ask);

    *received = ask.results[0];

    return error;
}

/* Whether what one end sends comes to the other, a few bytes that go at once. */
static int net_passes(uint32_t from, uint32_t to, const char *text)
{
    char got[64];
    uint32_t length = app_strlen(text);
    uint32_t count = 0;
    uint32_t sent;

    if (net_send(from, text, length, &sent) != 0 || sent != length) {
        return 0;
    }
    while (count < length) {
        uint32_t part;

        if (net_receive(to, got + count, sizeof(got) - count, &part) != 0 || part == 0) {
            return 0;
        }
        count += part;
    }

    return count == length && app_bytes_equal(got, text, length);
}

/* Whether the other end's bytes have come to their end, with none left. */
static int net_ended(uint32_t socket)
{
    char byte;
    uint32_t received;

    return net_receive(socket, &byte, 1, &received) == 0 && received == 0;
}

#endif /* APP_NET_H */
