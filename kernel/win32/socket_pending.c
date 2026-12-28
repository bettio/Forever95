/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "socket_pending.h"

#include "kernel32/waitable.h"
#include "libk.h"
#include "net_client.h"
#include "overlapped.h"
#include "process.h"
#include "socket_watch.h"
#include "user_access.h"

/* What a structure has in its first word while the system knows the call, and after it: an address
 * of the system's on Windows 95, a number of no meaning here, never the same twice. */
#define SYSTEMS_OWN 0x80000000U

typedef struct PendingMove
{
    /* The next one, in the order they were made, those of all sockets together. */
    struct PendingMove *next;
    /* Never 0, but for a place that is free. */
    uint32_t tag;
    /* The socket's record, by its owner's number. */
    uint32_t owner;
    Win32Process *process;
    PendingCall call;
    /* The network process has a request about it. */
    bool asked;
    /* It was waiting when another took what had come: it is over now with whatever is left. */
    bool last_try;
    /* How long the datagram is that a read is to have, of which it may get a part. */
    uint32_t whole;
} PendingMove;

typedef struct PendingPage
{
    struct PendingPage *next;
    uint32_t live;
    PendingMove moves[(SOCKET_PAGE_SIZE - 2U * sizeof(uint32_t)) / sizeof(PendingMove)];
} PendingPage;

_Static_assert(sizeof(PendingPage) <= SOCKET_PAGE_SIZE, "a page of them is a page");

#define MOVES_A_PAGE (sizeof(((PendingPage *) 0)->moves) / sizeof(PendingMove))

static PendingPage *pages;
static PendingMove *first;
static uint32_t last_tag;
static uint32_t live;

static PendingMove *take_place(void)
{
    PendingPage *page = pages;

    while (page != NULL && page->live == MOVES_A_PAGE) {
        page = page->next;
    }
    if (page == NULL) {
        page = sockets_take_page();
        if (page == NULL) {
            return NULL;
        }
        memset(page, 0, sizeof(*page));
        page->next = pages;
        pages = page;
    }

    uint32_t place = 0;

    while (page->moves[place].tag != 0) {
        place++;
    }
    page->live++;
    live++;

    return &page->moves[place];
}

static void give_place(PendingMove *move)
{
    PendingPage *page = (PendingPage *) ((uintptr_t) move & ~(uintptr_t) (SOCKET_PAGE_SIZE - 1U));

    move->tag = 0;
    live--;
    if (--page->live == 0) {
        PendingPage **at = &pages;

        while (*at != page) {
            at = &(*at)->next;
        }
        *at = page->next;
        sockets_give_page(page);
    }
}

static PendingMove *find(uint32_t tag)
{
    PendingMove *move = first;

    while (move != NULL && move->tag != tag) {
        move = move->next;
    }

    return move;
}

static PendingMove *first_of(const Socket *socket, bool send)
{
    PendingMove *move = first;

    while (move != NULL && (move->owner != socket->owner || move->call.send != send)) {
        move = move->next;
    }

    return move;
}

bool socket_pending_any(const Socket *socket, bool send)
{
    return first_of(socket, send) != NULL;
}

static uint32_t new_tag(void)
{
    last_tag = (last_tag + 1U) & ~SYSTEMS_OWN;

    return (last_tag != 0 ? last_tag : ++last_tag) | SYSTEMS_OWN;
}

static void write_words(const VmSpace *space, uint32_t overlapped, uint32_t internal,
                        uint32_t bytes)
{
    const uint32_t words[] = {internal, bytes};

    /* A program that has given the memory away meanwhile hears by the event alone. */
    (void) user_copy_to(space, overlapped, words, sizeof(words));
}

void socket_pending_say(const PendingCall *call, uint32_t bytes)
{
    write_words(process_space(), call->overlapped, new_tag(), bytes);
    waitable_set_event(&call->event->as.event);
}

bool socket_pending_add(Socket *socket, const PendingCall *call)
{
    PendingMove *move = take_place();
    PendingMove **last = &first;

    if (move == NULL) {
        return false;
    }
    *move = (PendingMove) {
        .tag = new_tag(), .owner = socket->owner, .process = process_current(), .call = *call};
    shared_objects_hold(call->event);
    /* A write is counted as if it were done from the beginning (Q114OVR). */
    write_words(process_space(), call->overlapped, move->tag, call->send ? call->length : 0);
    while (*last != NULL) {
        last = &(*last)->next;
    }
    *last = move;
    socket_pending_look(socket);

    return true;
}

static void finish(PendingMove *move, uint32_t bytes)
{
    PendingMove **at = &first;

    while (*at != move) {
        at = &(*at)->next;
    }
    *at = move->next;
    write_words(process_space_of(move->process), move->call.overlapped, move->tag, bytes);
    waitable_set_event(&move->call.event->as.event);
    (void) shared_objects_release(shared_objects_machine(), move->call.event);
    give_place(move);
}

/* A socket that is to receive no more keeps its reads until it is closed (Q114OVE, shut). */
static bool can_go_on(const Socket *socket, bool send)
{
    uint32_t state = socket->known.state;

    return send ? (state & NET_STATE_WRITABLE) != 0
                : (state & (NET_STATE_READABLE | NET_STATE_DEAF)) == NET_STATE_READABLE;
}

/* Ask for the rest of it, if there is room to. */
static void ask(PendingMove *move, Socket *socket)
{
    const PendingCall *call = &move->call;
    uint32_t left = call->length - call->moved;
    uint32_t length = left < NET_AREA_SIZE ? left : NET_AREA_SIZE;
    NetRequest request = {.op = call->send ? NET_OP_SEND : NET_OP_RECEIVE,
                          .socket = socket->number};
    uint32_t room;

    if (!net_client_try_room(length, &room)) {
        return;
    }
    if (call->send && !user_copy_from(process_space_of(move->process), net_client_room_bytes(room),
                                      call->bytes + call->moved, length)) {
        net_client_return_room(room);
        finish(move, 0);
        return;
    }
    move->asked = true;
    move->whole = socket->known.waiting;
    socket_watch_asking(socket, &request);
    net_client_ask_beside(room, &request, move->tag);
}

static void look_at(Socket *socket, bool send)
{
    PendingMove *move = first_of(socket, send);

    while (move != NULL && socket->dead) {
        finish(move, 0);
        move = first_of(socket, send);
    }
    if (move != NULL && !move->asked && (move->last_try || can_go_on(socket, send))) {
        ask(move, socket);
    }
}

void socket_pending_look(Socket *socket)
{
    if (first != NULL) {
        look_at(socket, false);
        look_at(socket, true);
    }
}

void socket_pending_room(void)
{
    for (PendingMove *move = first; move != NULL; move = move->next) {
        Socket *socket = move->asked ? NULL : sockets_find(move->owner);

        if (socket != NULL && first_of(socket, move->call.send) == move &&
            (move->last_try || can_go_on(socket, move->call.send))) {
            ask(move, socket);
            /* The list may have changed under it. */
            return;
        }
    }
}

/* Whoever else waits to read has only what this one left (Q114OVR, two). */
static void hurry_the_others(const PendingMove *served)
{
    for (PendingMove *move = served->next; move != NULL; move = move->next) {
        move->last_try = move->last_try || (move->owner == served->owner && !move->call.send);
    }
}

static void take_read(PendingMove *move, const NetAnswer *answer, const uint8_t *bytes)
{
    uint32_t came = answer->results[0];

    if (answer->error == NET_ERROR_WOULD_BLOCK && !move->last_try) {
        return;
    }
    if (answer->error != 0 ||
        !user_copy_to(process_space_of(move->process), move->call.bytes, bytes, came)) {
        came = 0;
    } else {
        hurry_the_others(move);
        /* Of a datagram that is longer than the room the program hears its whole length. */
        if ((answer->results[1] & NET_FLAG_TRUNCATED) != 0 && move->whole > came) {
            came = move->whole;
        }
    }
    finish(move, came);
}

static void take_write(PendingMove *move, const NetAnswer *answer)
{
    if (answer->error == NET_ERROR_WOULD_BLOCK) {
        return;
    }
    move->call.moved += answer->error == 0 ? answer->results[0] : 0;
    if (answer->error != 0 || move->call.moved >= move->call.length) {
        finish(move, answer->error == 0 ? move->call.length : 0);
    }
}

void socket_pending_answered(uint32_t tag, const NetAnswer *answer, const uint8_t *bytes)
{
    PendingMove *move = find(tag);

    /* Its handle was closed meanwhile, and the bytes that came are nobody's. */
    if (move == NULL) {
        return;
    }

    uint32_t owner = move->owner;
    Socket *socket = sockets_find(owner);
    NetRequest request = {.op = move->call.send ? NET_OP_SEND : NET_OP_RECEIVE};

    if (socket != NULL) {
        socket_watch_asked(socket, &request, answer->error);
    }
    /* Still asked while the socket is told of: what it says is not to be asked for again yet. */
    sockets_told(owner, &answer->report);
    move->asked = false;
    if (move->call.send) {
        take_write(move, answer);
    } else {
        take_read(move, answer, bytes);
    }
    socket = sockets_find(owner);
    if (socket != NULL) {
        socket_watch_look(socket);
        socket_pending_look(socket);
    }
}

void socket_pending_closed(const ProcessHandles *handles, uint32_t handle)
{
    PendingMove *move = first;

    while (move != NULL) {
        PendingMove *next = move->next;

        if (move->call.handle == handle && process_handles_of(move->process) == handles) {
            finish(move, 0);
        }
        move = next;
    }
}

void socket_pending_unasked(void)
{
    for (PendingMove *move = first; move != NULL; move = move->next) {
        move->asked = false;
    }
}

uint32_t socket_pending_live(void)
{
    return live;
}
