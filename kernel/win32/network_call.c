/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network as programs ask for it (ADR-702). A program's request is passed
 * on as it is: what an operation is for only WSOCK32.DLL and the network
 * process know. The kernel has to know which way its bytes go.
 */

#include "network_call.h"

#include "forever95/net_call.h"
#include "libk.h"
#include "net_client.h"
#include "process.h"
#include "user_startup.h"

_Static_assert(NET_CALL == SYSCALL_NETWORK, "the call WSOCK32.DLL makes is the one served here");

typedef enum
{
    NetBytesRefused,
    NetBytesNone,
    NetBytesIn,
    NetBytesOut
} net_bytes_t;

/* An operation that is not here is no program's to ask. */
static const uint8_t bytes_of[] = {
    [NET_OP_STATUS] = NetBytesOut,
};

static uint32_t serve_ask(uint32_t at)
{
    NetAsk ask;
    NetAnswer answer;
    uint32_t room;

    if (!process_copy_in(&ask, (const void *) (uintptr_t) at, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }

    net_bytes_t bytes =
        ask.op < sizeof(bytes_of) ? (net_bytes_t) bytes_of[ask.op] : NetBytesRefused;

    if (bytes == NetBytesRefused) {
        return NET_CALL_REFUSED;
    }
    if (bytes == NetBytesNone) {
        ask.length = 0;
    }
    if (ask.length > NET_AREA_SIZE) {
        if (bytes == NetBytesIn) {
            return NET_ERROR_MESSAGE_SIZE;
        }
        ask.length = NET_AREA_SIZE;
    }

    void *data = (void *) (uintptr_t) ask.data;

    /* Looked at before anything is asked: bytes received for nobody would be lost. */
    if (bytes == NetBytesOut && !process_user_writable(data, ask.length)) {
        return NET_CALL_BAD_POINTER;
    }
    if (!net_client_take_room(ask.length, &room)) {
        return NET_CALL_NO_NETWORK;
    }
    if (bytes == NetBytesIn && !process_copy_in(net_client_room_bytes(room), data, ask.length)) {
        net_client_give_room(room);
        return NET_CALL_BAD_POINTER;
    }

    NetRequest request = {.op = ask.op, .address = ask.address};

    memcpy(request.arguments, ask.arguments, sizeof(ask.arguments));
    if (!net_client_ask(room, &request, &answer)) {
        return NET_CALL_NO_NETWORK;
    }

    bool copied = bytes != NetBytesOut || answer.error != 0 ||
                  process_copy_out(data, net_client_room_bytes(room), answer.results[0]);

    net_client_give_room(room);
    ask.address = answer.address;
    memcpy(ask.results, answer.results, sizeof(ask.results));
    ask.report = answer.report;
    if (!copied || !process_copy_out((void *) (uintptr_t) at, &ask, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }

    return answer.error;
}

uint32_t network_call_serve(uint32_t call, uint32_t at)
{
    switch (call) {
    case NET_CALL_ASK:
        return serve_ask(at);
    default:
        return NET_CALL_REFUSED;
    }
}
