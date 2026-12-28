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
#include "scheduler.h"
#include "socket_watch.h"
#include "sockets.h"
#include "thread.h"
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
    [NET_OP_CONFIGURE] = FOR_PROGRAMS | BYTES_IN,
    [NET_OP_LOOK_UP] = FOR_PROGRAMS | MAKES_A_SOCKET | BYTES_IN,
    [NET_OP_ECHO] = FOR_PROGRAMS | MAKES_A_SOCKET | BYTES_IN,
};

/* NET_ERROR_DOWN for one whose network process has ended, which is told all the same. */
static uint32_t find_socket(uint32_t handle, Socket **out)
{
    const Win32HandleEntry *entry = handle_table_find(process_handles(), handle);

    if (entry == NULL || entry->type != Win32HandleSocket) {
        return NET_ERROR_NOT_SOCKET;
    }
    *out = entry->object;

    return (*out)->dead ? NET_ERROR_DOWN : 0;
}

static uint32_t close_socket(NetAsk *ask)
{
    if (ask->socket == 0) {
        ask->results[0] = handle_table_close_sockets(process_handles());
        return 0;
    }

    const Win32HandleEntry *entry = handle_table_find(process_handles(), ask->socket);

    if (entry == NULL || entry->type != Win32HandleSocket) {
        return NET_ERROR_NOT_SOCKET;
    }
    (void) handle_table_close(process_handles(), ask->socket);

    return 0;
}

/*
 * The answer has a new socket's number: a handle to it takes that one's place,
 * or it goes again. One that was accepted waits, or does not, as the listening
 * one does (Q114LST), and is watched as that one is (Q114ASE).
 */
static uint32_t give_handle(uint32_t owner, const uint32_t notes[NET_NOTES], const Socket *listener,
                            NetAnswer *answer)
{
    Socket *made = sockets_find(owner);

    if (answer->error != 0) {
        socket_drop(made);
        return answer->error;
    }
    socket_made(made, answer->results[0]);
    memcpy(made->notes, notes, sizeof(made->notes));
    answer->results[0] = handle_table_add(process_handles(), Win32HandleSocket, made);
    if (answer->results[0] == WIN32_HANDLE_NONE) {
        socket_drop(made);
        return NET_ERROR_TOO_MANY;
    }
    socket_hold(made);
    if (listener != NULL) {
        socket_watch_inherit(made, listener, answer->results[0]);
    }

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
        socket_watch_asking(socket, &request);
    }
    if (made != NULL) {
        request.arguments[NET_ARGUMENT_OWNER] = made->owner;
    }
    if (!net_client_ask(room, &request, &answer)) {
        return socket != NULL ? NET_ERROR_DOWN : NET_CALL_NO_NETWORK;
    }

    /* Either socket may be gone: its number finds nothing then. */
    socket = owner != 0 ? sockets_find(owner) : NULL;
    if (socket != NULL) {
        socket_watch_asked(socket, &request, answer.error);
        sockets_told(owner, &answer.report);
        socket_watch_look(socket);
        memcpy(ask->notes, socket->notes, sizeof(ask->notes));
    }
    if (made != NULL) {
        answer.error =
            give_handle(request.arguments[NET_ARGUMENT_OWNER], ask->notes, socket, &answer);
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

/* A request of the program's, whose bytes alone are in its own memory. */
static uint32_t pass_on(NetAsk *ask)
{
    uint8_t kind = ask->op < sizeof(operations) ? operations[ask->op] : 0;
    uint32_t room;

    memset(ask->notes, 0, sizeof(ask->notes));
    if (ask->op == NET_OP_CLOSE) {
        return close_socket(ask);
    }
    if (kind == 0) {
        return NET_CALL_REFUSED;
    }
    if ((kind & (BYTES_IN | BYTES_OUT)) == 0) {
        ask->length = 0;
    }
    if (ask->length > NET_AREA_SIZE) {
        if ((kind & BYTES_IN) != 0) {
            return NET_ERROR_MESSAGE_SIZE;
        }
        ask->length = NET_AREA_SIZE;
    }

    /* Looked at before anything is asked: bytes received for nobody would be lost. */
    if ((kind & BYTES_OUT) != 0 &&
        !process_user_writable((void *) (uintptr_t) ask->data, ask->length)) {
        return NET_CALL_BAD_POINTER;
    }
    if ((kind & OF_A_SOCKET) != 0) {
        Socket *socket;
        uint32_t error = find_socket(ask->socket, &socket);

        if (error != 0) {
            return error;
        }
    }
    if (!net_client_take_room(ask->length, &room)) {
        return (kind & OF_A_SOCKET) != 0 ? NET_ERROR_DOWN : NET_CALL_NO_NETWORK;
    }

    return ask_in_room(room, kind, ask);
}

static uint32_t serve_ask(uint32_t at)
{
    NetAsk ask;

    /* To be written too: it is where a new socket's handle goes. */
    if (!process_user_writable((void *) (uintptr_t) at, sizeof(ask)) ||
        !process_copy_in(&ask, (const void *) (uintptr_t) at, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }

    uint32_t error = pass_on(&ask);

    if (!process_copy_out((void *) (uintptr_t) at, &ask, sizeof(ask))) {
        return NET_CALL_BAD_POINTER;
    }

    return error;
}

/* The scheduler's tick, as KERNEL32's waits count it. */
#define MILLISECONDS_PER_TICK 10U

/* A time a wait may take, NET_WAIT_FOR_EVER for any. */
typedef struct
{
    bool for_ever;
    uint32_t deadline;
} Patience;

static Patience patience_of(uint32_t milliseconds)
{
    uint32_t ticks = milliseconds / MILLISECONDS_PER_TICK +
                     (milliseconds % MILLISECONDS_PER_TICK != 0 ? 1U : 0U);

    return (Patience) {.for_ever = milliseconds == NET_WAIT_FOR_EVER,
                       .deadline = scheduler_ticks() + ticks};
}

/* Whether any of it is left, and for how many ticks a thread may block then. */
static bool patience_left(const Patience *patience, uint32_t *ticks)
{
    int32_t left = (int32_t) (patience->deadline - scheduler_ticks());

    *ticks = patience->for_ever ? THREAD_NO_DEADLINE : (uint32_t) left;

    return patience->for_ever || left > 0;
}

/* What the program waits for, looked at once; the socket, when there is one, or NULL. */
typedef struct
{
    uint32_t ready;
    Socket *socket;
} Looked;

/*
 * Each one's state as it is now, told to the program. Every handle is looked
 * for again each time: it may have been closed since.
 */
static uint32_t look_at_all(const NetWait *wait, Looked *looked)
{
    looked->ready = 0;
    looked->socket = NULL;
    for (uint32_t i = 0; i < wait->count; i++) {
        void *at = (void *) (uintptr_t) (wait->waited + i * sizeof(NetWaited));
        NetWaited one;

        if (!process_copy_in(&one, at, sizeof(one))) {
            return NET_CALL_BAD_POINTER;
        }
        if (one.socket == 0) {
            if (!net_client_offered()) {
                return NET_CALL_NO_NETWORK;
            }
            one.found = net_client_state()->state;
            one.error = net_client_state()->error;
            one.flags = 0;
        } else {
            uint32_t error = find_socket(one.socket, &looked->socket);

            /* One that is dead has a state all the same, which nobody waits past. */
            if (error == NET_ERROR_NOT_SOCKET) {
                return error;
            }
            one.found = looked->socket->known.state;
            one.error = looked->socket->known.error;
            one.flags = looked->socket->notes[NET_NOTE_FLAGS];
            looked->ready += error != 0 && (one.found & one.states) == 0 ? 1U : 0U;
            looked->socket->watched = looked->socket->watched || wait->count != 1U;
        }
        looked->ready += (one.found & one.states) != 0 ? 1U : 0U;
        if (!process_copy_out(at, &one, sizeof(one))) {
            return NET_CALL_BAD_POINTER;
        }
    }

    return 0;
}

static uint32_t serve_wait(uint32_t at)
{
    NetWait wait;
    Looked looked;

    if (!process_user_writable((void *) (uintptr_t) at, sizeof(wait)) ||
        !process_copy_in(&wait, (const void *) (uintptr_t) at, sizeof(wait))) {
        return NET_CALL_BAD_POINTER;
    }
    if (wait.count > NET_WAITED_MAX) {
        return NET_CALL_REFUSED;
    }

    Patience patience = patience_of(wait.milliseconds);

    for (;;) {
        uint32_t error = look_at_all(&wait, &looked);
        uint32_t ticks;

        if (error != 0) {
            return error;
        }
        if (looked.ready != 0 || !patience_left(&patience, &ticks)) {
            break;
        }
        sockets_wait(wait.count == 1U ? looked.socket : NULL, ticks);
    }
    wait.ready = looked.ready;

    return process_copy_out((void *) (uintptr_t) at, &wait, sizeof(wait)) ? 0
                                                                          : NET_CALL_BAD_POINTER;
}

static uint32_t serve_note(uint32_t at)
{
    NetNote note;
    Socket *socket;

    if (!process_copy_in(&note, (const void *) (uintptr_t) at, sizeof(note))) {
        return NET_CALL_BAD_POINTER;
    }
    if (note.which >= NET_NOTES) {
        return NET_CALL_REFUSED;
    }

    uint32_t error = find_socket(note.socket, &socket);

    /* One that is dead has them all the same. */
    if (error != NET_ERROR_NOT_SOCKET) {
        socket->notes[note.which] = (socket->notes[note.which] & note.keep) | note.set;
        error = 0;
    }

    return error;
}

static uint32_t serve_watch(uint32_t at)
{
    NetWatch watch;
    Socket *socket;

    if (!process_copy_in(&watch, (const void *) (uintptr_t) at, sizeof(watch))) {
        return NET_CALL_BAD_POINTER;
    }

    uint32_t error = find_socket(watch.socket, &socket);

    return error != 0 ? error : socket_watch_set(socket, &watch);
}

/* WSAEINTR: the socket was closed under a call that waited for it, as closesocket() ends one. */
#define CLOSED_MEANWHILE (NET_ERROR_BASE + 4U)
/* WSAEFAULT: the program's memory went meanwhile. */
#define NOT_THE_PROGRAMS (NET_ERROR_BASE + 14U)

/* Until the socket has the state: 0, or why nobody is to wait for it any longer. */
static uint32_t wait_for_state(uint32_t handle, uint32_t state, uint32_t milliseconds)
{
    Patience patience = patience_of(milliseconds);
    Socket *socket;

    for (;;) {
        uint32_t error = find_socket(handle, &socket);
        uint32_t ticks;

        if (error == NET_ERROR_NOT_SOCKET) {
            return CLOSED_MEANWHILE;
        }
        if (error != 0 || (socket->known.state & state) != 0) {
            return error;
        }
        if (!patience_left(&patience, &ticks)) {
            return NET_ERROR_TIMED_OUT;
        }
        sockets_wait(socket, ticks);
    }
}

uint32_t network_call_move(uint32_t handle, bool send, void *bytes, uint32_t length,
                           uint32_t *moved)
{
    const uint32_t state = send ? NET_STATE_WRITABLE : NET_STATE_READABLE;
    const uint32_t time = send ? NET_NOTE_SEND_TIME : NET_NOTE_RECEIVE_TIME;

    *moved = 0;
    for (;;) {
        uint32_t left = length - *moved;
        NetAsk ask = {.op = send ? NET_OP_SEND : NET_OP_RECEIVE,
                      .socket = handle,
                      .data = (uint32_t) (uintptr_t) bytes + *moved,
                      .length = left < NET_AREA_SIZE ? left : NET_AREA_SIZE};
        uint32_t error = pass_on(&ask);

        if (error == 0) {
            *moved += ask.results[0];
            if (!send) {
                return (ask.results[1] & NET_FLAG_TRUNCATED) != 0 ? NET_ERROR_MESSAGE_SIZE : 0;
            }
            if (*moved >= length) {
                return 0;
            }
            continue;
        }
        if (error == NET_CALL_BAD_POINTER) {
            return NOT_THE_PROGRAMS;
        }
        if (error != NET_ERROR_WOULD_BLOCK) {
            return error;
        }
        /* Nothing ever comes to where nobody can send. */
        if ((ask.report.state & NET_STATE_BOUND) == 0) {
            return NET_ERROR_INVALID;
        }
        if ((ask.notes[NET_NOTE_FLAGS] & NET_NOTED_NO_WAITING) != 0) {
            return *moved != 0 ? 0 : NET_ERROR_WOULD_BLOCK;
        }
        error = wait_for_state(handle, state, ask.notes[time] - 1U);
        if (error != 0) {
            return error;
        }
    }
}

/* As much as can be moved now: NET_ERROR_WOULD_BLOCK when the rest is to come. */
static uint32_t move_at_once(PendingCall *call, uint32_t whole)
{
    NetAsk ask = {.op = call->send ? NET_OP_SEND : NET_OP_RECEIVE,
                  .socket = call->handle,
                  .data = call->bytes,
                  .length = call->length < NET_AREA_SIZE ? call->length : NET_AREA_SIZE};
    uint32_t error = pass_on(&ask);

    if (error != 0) {
        /* A connection that was cut is no error of a read's, but the end of what comes (Q114OVE).
         */
        return !call->send && (ask.report.state & NET_STATE_ENDED) != 0 ? 0 : error;
    }
    call->moved = ask.results[0];
    if (!call->send) {
        /* Of a datagram that is longer than the room the program hears its whole length. */
        if ((ask.results[1] & NET_FLAG_TRUNCATED) != 0 && whole > call->moved) {
            call->moved = whole;
        }
        return 0;
    }

    return call->moved < call->length ? NET_ERROR_WOULD_BLOCK : 0;
}

uint32_t network_call_start(PendingCall *call)
{
    Socket *socket;
    uint32_t error = find_socket(call->handle, &socket);

    if (error == 0) {
        error = socket_pending_any(socket, call->send) ? NET_ERROR_WOULD_BLOCK
                                                       : move_at_once(call, socket->known.waiting);
    }
    if (error == NET_ERROR_WOULD_BLOCK) {
        error = find_socket(call->handle, &socket);
        if (error == 0 && (socket->known.state & NET_STATE_BOUND) == 0) {
            error = NET_ERROR_INVALID;
        }
        if (error == 0 && socket_pending_add(socket, call)) {
            return 0;
        }
    }
    socket_pending_say(call, error == 0 ? call->moved : 0);

    return error == 0 ? 0 : NETWORK_CALL_FAILED;
}

uint32_t network_call_serve(uint32_t call, uint32_t at)
{
    switch (call) {
    case NET_CALL_ASK:
        return serve_ask(at);
    case NET_CALL_WAIT:
        return serve_wait(at);
    case NET_CALL_NOTE:
        return serve_note(at);
    case NET_CALL_WATCH:
        return serve_watch(at);
    default:
        return NET_CALL_REFUSED;
    }
}
