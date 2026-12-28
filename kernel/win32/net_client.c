/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The region is used only while the kernel lock is held, and never kept over a
 * wait: a thread that comes back from one looks whether the offer is still the
 * one it knew. So the region is let go at once when the process ends.
 */

#include "net_client.h"

#include "libk.h"
#include "physmap.h"
#include "scheduler.h"
#include "socket_pending.h"
#include "sockets.h"
#include "thread.h"
#include "wait_queue.h"

typedef struct
{
    bool offered;
    /* Counts the offers, so that a thread that waited can tell its own from a later one. */
    uint32_t generation;
    Component *server;
    uint32_t server_generation;
    uint32_t channel;
    ComponentRegion *region;
    NetLink link;
    NetReport state;
    /* The threads that wait for a room, each with how many bytes it wants, the oldest first. */
    WaitQueue wanting;
    /* The thread that waits for each room's answer. */
    WaitQueue answered[NET_SLOTS];
    /* A room nobody waits for while the process has its request. */
    bool abandoned[NET_SLOTS];
    /* The owner of the socket each room's request makes, or 0. */
    uint32_t makes[NET_SLOTS];
    /* What a request that no thread waits for was asked under, or 0. */
    uint32_t beside[NET_SLOTS];
} NetClient;

/* What a thread's wait says of the room it holds: the room and the offer it is of, never 0. */
#define HELD_ROOM_BITS 5U
#define HELD_ROOM_MASK ((1U << HELD_ROOM_BITS) - 1U)

_Static_assert(NET_SLOTS <= HELD_ROOM_MASK, "every room's number and one more fit");

static NetClient network;

static bool still(uint32_t generation)
{
    return network.offered && network.generation == generation;
}

static void notify(void)
{
    component_notify_from_kernel(network.server, network.server_generation, network.channel);
}

static void wake_all(WaitQueue *queue)
{
    Thread *thread;

    while ((thread = wait_queue_pop(queue)) != NULL) {
        scheduler_wake(thread, 0);
    }
}

static uint32_t held_name(uint32_t room)
{
    return network.generation << HELD_ROOM_BITS | (room + 1U);
}

/*
 * Rooms go to those who wait for one in the order they came, handed to each
 * before it runs again: nobody overtakes one that wants many blocks, which
 * would never find them free otherwise. Sockets to close come before them all:
 * each gives something back.
 */
static void hand_out(void)
{
    Thread *thread;
    uint32_t room;

    sockets_close_left();
    while (network.link.served && (thread = wait_queue_first(&network.wanting)) != NULL &&
           net_link_take(&network.link, thread->wait.target, &room)) {
        wait_queue_pop(&network.wanting);
        thread->wait.network_room = held_name(room);
        scheduler_wake(thread, 0);
    }
    if (network.link.served && wait_queue_first(&network.wanting) == NULL) {
        socket_pending_room();
    }
}

bool net_client_offer(Component *server, ComponentRegion *region, uint32_t channel)
{
    if (network.offered) {
        return false;
    }

    uint32_t generation = network.generation + 1U;

    memset(&network, 0, sizeof(network));
    wait_queue_init(&network.wanting);
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        wait_queue_init(&network.answered[i]);
    }
    network.offered = true;
    network.generation = generation;
    network.server = server;
    network.server_generation = server->generation;
    network.channel = channel;
    network.region = region;
    component_region_hold(region);
    sockets_use(region->allocator);
    net_link_start(&network.link, phys_to_virt(region->frames.base));

    return true;
}

static void end_offer(void)
{
    network.offered = false;
    component_region_unhold(network.region);
    network.region = NULL;
    sockets_server_ended();
    wake_all(&network.wanting);
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        wake_all(&network.answered[i]);
    }
}

void net_client_server_ended(const Component *server)
{
    if (network.offered && network.server == server) {
        end_offer();
    }
}

static void learn_network(const NetReport *report)
{
    if (net_link_learn(&network.state, report)) {
        sockets_network_changed();
    }
}

/* An answer nobody waits for: a socket that was made with it has to be closed. */
static void finish_for_nobody(uint32_t room)
{
    NetAnswer answer;
    uint32_t owner = network.makes[room];

    net_link_read(&network.link, room, &answer);
    network.abandoned[room] = false;
    net_link_give(&network.link, room);
    if (owner != 0) {
        sockets_answered_nobody(owner, &answer);
    }
}

static void answer_beside(uint32_t room)
{
    uint32_t tag = network.beside[room];
    NetAnswer answer;

    net_link_read(&network.link, room, &answer);
    network.beside[room] = 0;
    socket_pending_answered(tag, &answer, net_link_bytes(&network.link, room));
    net_link_give(&network.link, room);
}

void net_client_notified(void)
{
    NetEvent event;

    if (!network.offered) {
        return;
    }
    switch (net_link_look(&network.link)) {
    case NetLinkNotYet:
        return;
    case NetLinkForeign:
        end_offer();
        return;
    case NetLinkServed:
        break;
    }

    while (net_link_next_event(&network.link, &event)) {
        if (event.owner == NET_OWNER_NETWORK) {
            learn_network(&event.report);
        } else {
            sockets_told(event.owner, &event.report);
        }
    }
    if (net_link_events_awaited(&network.link)) {
        notify();
    }
    for (uint32_t room = 0; room < NET_SLOTS; room++) {
        if (!net_link_answered(&network.link, room)) {
            continue;
        }
        if (network.beside[room] != 0) {
            answer_beside(room);
        } else if (network.abandoned[room]) {
            finish_for_nobody(room);
        } else {
            wake_all(&network.answered[room]);
        }
    }
    hand_out();
}

bool net_client_offered(void)
{
    return network.offered;
}

const NetReport *net_client_state(void)
{
    return &network.state;
}

bool net_client_take_room(uint32_t bytes, uint32_t *room_out)
{
    Thread *thread = thread_current();

    if (!network.offered) {
        return false;
    }
    if (network.link.served && wait_queue_first(&network.wanting) == NULL &&
        net_link_take(&network.link, bytes, room_out)) {
        thread->wait.network_room = held_name(*room_out);
        return true;
    }

    thread_wait_for_network(&network.wanting, bytes, THREAD_NO_DEADLINE);
    /* What it was handed is of the offer there is, or it was woken because that one ended. */
    if (thread->wait.network_room == 0 || !still(thread->wait.network_room >> HELD_ROOM_BITS)) {
        thread->wait.network_room = 0;
        return false;
    }
    *room_out = (thread->wait.network_room & HELD_ROOM_MASK) - 1U;

    return true;
}

uint8_t *net_client_room_bytes(uint32_t room)
{
    return net_link_bytes(&network.link, room);
}

bool net_client_try_room(uint32_t bytes, uint32_t *room_out)
{
    return network.offered && network.link.served && wait_queue_first(&network.wanting) == NULL &&
           net_link_take(&network.link, bytes, room_out);
}

void net_client_return_room(uint32_t room)
{
    net_link_give(&network.link, room);
}

void net_client_ask_beside(uint32_t room, const NetRequest *request, uint32_t tag)
{
    network.makes[room] = 0;
    network.beside[room] = tag;
    net_link_ask(&network.link, room, request);
    notify();
}

bool net_client_close(uint32_t socket, bool cut)
{
    NetRequest request = {.op = NET_OP_CLOSE, .socket = socket, .arguments = {cut ? 1U : 0U}};
    uint32_t room;

    if (!network.offered || !network.link.served || !net_link_take(&network.link, 0, &room)) {
        return false;
    }
    network.abandoned[room] = true;
    network.makes[room] = 0;
    net_link_ask(&network.link, room, &request);
    notify();

    return true;
}

bool net_client_ask(uint32_t room, const NetRequest *request, NetAnswer *answer)
{
    uint32_t generation = network.generation;

    network.makes[room] = request->arguments[NET_ARGUMENT_OWNER];
    net_link_ask(&network.link, room, request);
    notify();
    while (still(generation) && !net_link_answered(&network.link, room)) {
        thread_wait_for_network(&network.answered[room], 0, THREAD_NO_DEADLINE);
    }
    if (!still(generation)) {
        thread_current()->wait.network_room = 0;
        return false;
    }
    net_link_read(&network.link, room, answer);

    return true;
}

void net_client_give_room(uint32_t room)
{
    thread_current()->wait.network_room = 0;
    net_link_give(&network.link, room);
    hand_out();
}

void net_client_abandon_room(uint32_t held)
{
    uint32_t room = (held & HELD_ROOM_MASK) - 1U;

    if (!still(held >> HELD_ROOM_BITS)) {
        return;
    }
    if (!network.link.rooms[room].asked) {
        net_link_give(&network.link, room);
    } else if (net_link_answered(&network.link, room)) {
        finish_for_nobody(room);
    } else {
        network.abandoned[room] = true;
        return;
    }
    hand_out();
}

uint32_t net_client_rooms_taken(void)
{
    uint32_t taken = 0;

    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        taken += network.offered && network.link.rooms[i].taken ? 1U : 0U;
    }

    return taken;
}
