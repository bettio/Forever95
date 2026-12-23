/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network as programs ask for it (ADR-702, ADR-703). A program's request is
 * passed on as it is: what an operation is for only WSOCK32.DLL and the network
 * process know. The kernel has to know which socket a handle is, which way the
 * bytes go, and what makes a socket of its own.
 */

#include "network_call.h"

#include "forever95/net_call.h"
#include "handle_table.h"
#include "libk.h"
#include "net_client.h"
#include "process.h"
#include "sockets.h"
#include "user_startup.h"

_Static_assert(NET_CALL == SYSCALL_NETWORK, "the call WSOCK32.DLL makes is the one served here");

/* What there is to know of an operation; one with nothing here is no program's to ask. */
#define FOR_PROGRAMS 0x01U
#define OF_A_SOCKET 0x02U
#define MAKES_A_SOCKET 0x04U
#define BYTES_IN 0x08U
#define BYTES_OUT 0x10U

static const uint8_t operations[] = {
    [NET_OP_OPEN] = FOR_PROGRAMS | MAKES_A_SOCKET,
    [NET_OP_BIND] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_LISTEN] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_ACCEPT] = FOR_PROGRAMS | OF_A_SOCKET | MAKES_A_SOCKET,
    [NET_OP_CONNECT] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_SEND] = FOR_PROGRAMS | OF_A_SOCKET | BYTES_IN,
    [NET_OP_RECEIVE] = FOR_PROGRAMS | OF_A_SOCKET | BYTES_OUT,
    [NET_OP_SHUTDOWN] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_NAME] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_SET_OPTION] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_GET_OPTION] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_STATE] = FOR_PROGRAMS | OF_A_SOCKET,
    [NET_OP_STATUS] = FOR_PROGRAMS | BYTES_OUT,
    [NET_OP_LOOK_UP] = FOR_PROGRAMS | MAKES_A_SOCKET | BYTES_IN,
};

static uint32_t find_socket(uint32_t handle, Socket **out)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);

    if (entry == NULL || entry->type != Win32HandleSocket) {
        return NET_ERROR_NOT_SOCKET;
    }
    *out = entry->object;

    return (*out)->dead ? NET_ERROR_DOWN : 0;
}

static uint32_t close_socket(uint32_t handle)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);

    if (entry == NULL || entry->type != Win32HandleSocket) {
        return NET_ERROR_NOT_SOCKET;
    }
    (void) handle_table_close(process_handles(), handle);

    return 0;
}

/* The answer has a new socket's number: a handle to it takes that one's place, or it goes again. */
static uint32_t give_handle(uint32_t owner, NetAnswer *answer)
{
    Socket *made = sockets_find(owner);

    if (answer->error != 0) {
        socket_drop(made);
        return answer->error;
    }
    socket_made(made, answer->results[0]);
    answer->results[0] = handle_table_add(process_handles(), Win32HandleSocket, made);
    if (answer->results[0] == WIN32_HANDLE_NONE) {
        socket_drop(made);
        return NET_ERROR_TOO_MANY;
    }
    socket_hold(made);

    return 0;
}

/*
 * The request, in the room the thread has. Whatever is known of a handle is
 * known from here on: other threads ran while this one waited for the room.
 */
static uint32_t ask_in_room(uint32_t room, uint8_t kind, NetAsk *ask)
{
    NetRequest request = {.op = ask->op, .address = ask->address};
    NetAnswer answer;
    Socket *socket = NULL;
    Socket *made = NULL;
    uint32_t error = 0;
    uint32_t owner = 0;
    void *data = (void *) (uintptr_t) ask->data;

    memcpy(request.arguments, ask->arguments, sizeof(ask->arguments));
    if ((kind & OF_A_SOCKET) != 0) {
        error = find_socket(ask->socket, &socket);
    }
    if (error == 0 && (kind & BYTES_IN) != 0 &&
        !process_copy_in(net_client_room_bytes(room), data, ask->length)) {
        error = NET_CALL_BAD_POINTER;
    }
    if (error == 0 && (kind & MAKES_A_SOCKET) != 0) {
        made = socket_new();
        error = made == NULL ? NET_ERROR_NO_BUFFERS : 0;
    }
    if (error != 0) {
        net_client_give_room(room);
        return error;
    }
    if (socket != NULL) {
        request.socket = socket->number;
        owner = socket->owner;
    }
    if (made != NULL) {
        request.arguments[NET_ARGUMENT_OWNER] = made->owner;
    }
    if (!net_client_ask(room, &request, &answer)) {
        return socket != NULL ? NET_ERROR_DOWN : NET_CALL_NO_NETWORK;
    }

    /* Either socket may be gone: its number finds nothing then. */
    if (owner != 0) {
        sockets_told(owner, &answer.report);
    }
    if (made != NULL) {
        answer.error = give_handle(request.arguments[NET_ARGUMENT_OWNER], &answer);
    } else if ((kind & BYTES_OUT) != 0 && answer.error == 0 &&
               !process_copy_out(data, net_client_room_bytes(room), answer.results[0])) {
        answer.error = NET_CALL_BAD_POINTER;
    }
    net_client_give_room(room);
    ask->address = answer.address;
    memcpy(ask->results, answer.results, sizeof(ask->results));
    ask->report = answer.report;

    return answer.error;
}

static uint32_t serve_ask(uint32_t at)
{
    NetAsk ask;
    uint32_t room;

    /* To be written too: it is where a new socket's handle goes. */
    if (!process_user_writable((void *) (uintptr_t) at, sizeof(ask)) ||
        !process_copy_in(&ask, (const void *) (uintptr_t) at, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }
    if (ask.op == NET_OP_CLOSE) {
        return close_socket(ask.socket);
    }

    uint8_t kind = ask.op < sizeof(operations) ? operations[ask.op] : 0;

    if (kind == 0) {
        return NET_CALL_REFUSED;
    }
    if ((kind & (BYTES_IN | BYTES_OUT)) == 0) {
        ask.length = 0;
    }
    if (ask.length > NET_AREA_SIZE) {
        if ((kind & BYTES_IN) != 0) {
            return NET_ERROR_MESSAGE_SIZE;
        }
        ask.length = NET_AREA_SIZE;
    }

    /* Looked at before anything is asked: bytes received for nobody would be lost. */
    if ((kind & BYTES_OUT) != 0 &&
        !process_user_writable((void *) (uintptr_t) ask.data, ask.length)) {
        return NET_CALL_BAD_POINTER;
    }
    if ((kind & OF_A_SOCKET) != 0) {
        Socket *socket;
        uint32_t error = find_socket(ask.socket, &socket);

        if (error != 0) {
            return error;
        }
    }
    if (!net_client_take_room(ask.length, &room)) {
        return (kind & OF_A_SOCKET) != 0 ? NET_ERROR_DOWN : NET_CALL_NO_NETWORK;
    }

    uint32_t error = ask_in_room(room, kind, &ask);

    if (!process_copy_out((void *) (uintptr_t) at, &ask, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }

    return error;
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
