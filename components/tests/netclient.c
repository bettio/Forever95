/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "netclient.h"

#include <stddef.h>
#include <string.h>

#include "forever95/wait_channel.h"
#include "microkit.h"
#include "sddf/util/fence.h"

/* How long nothing may happen before a wait is given up: five seconds of these. */
#define WAIT_MS 100U
#define WAITS 50U

static NetRegion *region;
static uint32_t channel;
static uint32_t sequence;
/* The server's start whose sockets these are. */
static uint32_t starts;

NetSocket netclient_network;

/* The newest report of each socket is kept; an owner here is the NetSocket's address. */
static void learn(NetSocket *socket, const NetReport *report)
{
    if (report->stamp != 0 && net_stamp_newer(report->stamp, socket->known.stamp)) {
        socket->known = *report;
    }
}

static void take_events(void)
{
    NetRegionHead *head = &region->head;

    while (head->event_head != head->event_tail) {
        THREAD_MEMORY_ACQUIRE();

        const NetEvent *event = &head->event[head->event_head % NET_EVENTS];

        learn(event->owner != NET_OWNER_NETWORK ? (NetSocket *) (uintptr_t) event->owner
                                                : &netclient_network,
              &event->report);
        THREAD_MEMORY_RELEASE();
        head->event_head++;
    }
    if (head->events_wait != 0) {
        head->events_wait = 0;
        microkit_notify(channel);
    }
}

static bool wait_a_while(uint32_t *waits)
{
    if (forever95_wait_channel(channel, WAIT_MS)) {
        *waits = 0;
    } else {
        ++*waits;
    }
    if (region->head.starts != starts) {
        return false;
    }
    take_events();

    return *waits < WAITS;
}

bool netclient_start(NetRegion *with, uint32_t on)
{
    uint32_t waits = 0;

    region = with;
    channel = on;
    while (*(volatile uint32_t *) &region->head.magic != NET_REGION_MAGIC) {
        if (!forever95_wait_channel(channel, WAIT_MS) && ++waits == WAITS) {
            return false;
        }
    }

    /* What is there is for one before this. */
    region->head.event_head = region->head.event_tail;
    starts = region->head.starts;

    return region->head.version == NET_REGION_VERSION;
}

uint32_t netclient_server_starts(void)
{
    return starts;
}

NetSlot *netclient_slot(uint32_t op, const NetSocket *socket)
{
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        NetSlot *slot = &region->head.slot[i];

        if (slot->state == NET_SLOT_FREE) {
            memset(slot, 0, sizeof(*slot));
            slot->op = op;
            slot->socket = socket != NULL ? socket->number : 0;
            return slot;
        }
    }

    return NULL;
}

void netclient_ask(NetSlot *slot)
{
    slot->sequence = ++sequence;
    THREAD_MEMORY_RELEASE();
    slot->state = NET_SLOT_ASKED;
    microkit_notify(channel);
}

uint32_t netclient_answer(NetSlot *slot, NetSocket *socket)
{
    uint32_t waits = 0;

    while (*(volatile uint32_t *) &slot->state != NET_SLOT_ANSWERED) {
        if (!wait_a_while(&waits)) {
            return NET_ERROR_TIMED_OUT;
        }
    }
    THREAD_MEMORY_ACQUIRE();
    if (socket != NULL) {
        learn(socket, &slot->report);
    }
    slot->state = NET_SLOT_FREE;

    return slot->error;
}

static uint32_t ask(NetSlot *slot, NetSocket *socket)
{
    netclient_ask(slot);

    return netclient_answer(slot, socket);
}

uint32_t netclient_wait(NetSocket *socket, uint32_t states)
{
    uint32_t waits = 0;

    take_events();
    while ((socket->known.state & states) == 0) {
        if (!wait_a_while(&waits)) {
            return 0;
        }
    }

    return socket->known.state & states;
}

uint32_t netclient_status(NetStatus *status)
{
    NetSlot *slot = netclient_slot(NET_OP_STATUS, NULL);

    slot->data_length = sizeof(*status);

    uint32_t error = ask(slot, &netclient_network);

    memcpy(status, region->data, sizeof(*status));

    return error;
}

uint32_t netclient_configure(uint32_t from, const NetConfiguration *configuration)
{
    NetSlot *slot = netclient_slot(NET_OP_CONFIGURE, NULL);

    slot->arguments[0] = from;
    slot->data_length = sizeof(*configuration);
    memcpy(region->data, configuration, sizeof(*configuration));

    return ask(slot, &netclient_network);
}

uint32_t netclient_open(NetSocket *socket, uint32_t kind)
{
    NetSlot *slot = netclient_slot(NET_OP_OPEN, NULL);

    *socket = (NetSocket) {0};
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[1] = kind;
    slot->arguments[3] = (uint32_t) (uintptr_t) socket;

    uint32_t error = ask(slot, NULL);

    socket->number = slot->results[0];

    return error;
}

uint32_t netclient_close(NetSocket *socket)
{
    uint32_t error = ask(netclient_slot(NET_OP_CLOSE, socket), NULL);

    /* Its last events are in the ring by now, and its memory may be another's next. */
    take_events();
    socket->number = 0;

    return error;
}

uint32_t netclient_bind(NetSocket *socket, const NetAddress *address)
{
    NetSlot *slot = netclient_slot(NET_OP_BIND, socket);

    slot->address = *address;

    return ask(slot, socket);
}

uint32_t netclient_name(NetSocket *socket, bool peer, NetAddress *address)
{
    NetSlot *slot = netclient_slot(NET_OP_NAME, socket);

    slot->arguments[0] = peer;

    uint32_t error = ask(slot, socket);

    *address = slot->address;

    return error;
}

uint32_t netclient_listen(NetSocket *socket, uint32_t backlog)
{
    NetSlot *slot = netclient_slot(NET_OP_LISTEN, socket);

    slot->arguments[0] = backlog;

    return ask(slot, socket);
}

uint32_t netclient_accept(NetSocket *listening, NetSocket *made, NetAddress *peer)
{
    for (;;) {
        NetSlot *slot = netclient_slot(NET_OP_ACCEPT, listening);

        *made = (NetSocket) {0};
        slot->arguments[3] = (uint32_t) (uintptr_t) made;

        uint32_t error = ask(slot, listening);

        made->number = slot->results[0];
        *peer = slot->address;
        if (error != NET_ERROR_WOULD_BLOCK) {
            return error;
        }
        if (netclient_wait(listening, NET_STATE_READABLE) == 0) {
            return NET_ERROR_TIMED_OUT;
        }
    }
}

uint32_t netclient_connect(NetSocket *socket, const NetAddress *address)
{
    NetSlot *slot = netclient_slot(NET_OP_CONNECT, socket);

    slot->address = *address;

    uint32_t error = ask(slot, socket);

    if (error != NET_ERROR_IN_PROGRESS) {
        return error;
    }
    switch (netclient_wait(socket, NET_STATE_CONNECTED | NET_STATE_FAILED)) {
    case 0:
        return NET_ERROR_TIMED_OUT;
    case NET_STATE_CONNECTED:
        return 0;
    default:
        return socket->known.error;
    }
}

uint32_t netclient_shutdown(NetSocket *socket, uint32_t how)
{
    NetSlot *slot = netclient_slot(NET_OP_SHUTDOWN, socket);

    slot->arguments[0] = how;

    return ask(slot, socket);
}

uint32_t netclient_set_option(NetSocket *socket, net_option_t option, int32_t value)
{
    NetSlot *slot = netclient_slot(NET_OP_SET_OPTION, socket);

    slot->arguments[0] = option;
    slot->arguments[1] = (uint32_t) value;

    return ask(slot, socket);
}

uint32_t netclient_send(NetSocket *socket, const void *bytes, uint32_t length, const NetAddress *to)
{
    const uint8_t *from = bytes;

    do {
        NetSlot *slot = netclient_slot(NET_OP_SEND, socket);
        uint32_t part = length < NET_AREA_SIZE ? length : NET_AREA_SIZE;

        memcpy(region->data, from, part);
        slot->data_length = part;
        if (to != NULL) {
            slot->address = *to;
        }

        uint32_t error = ask(slot, socket);

        if (error == NET_ERROR_WOULD_BLOCK) {
            if (netclient_wait(socket, NET_STATE_WRITABLE) == 0) {
                return NET_ERROR_TIMED_OUT;
            }
        } else if (error != 0) {
            return error;
        }
        from += slot->results[0];
        length -= slot->results[0];
    } while (length != 0);

    return 0;
}

uint32_t netclient_receive(NetSocket *socket, void *bytes, uint32_t size, NetAddress *from,
                           uint32_t *received)
{
    for (;;) {
        NetSlot *slot = netclient_slot(NET_OP_RECEIVE, socket);

        slot->data_length = size < NET_AREA_SIZE ? size : NET_AREA_SIZE;

        uint32_t error = ask(slot, socket);

        *received = slot->results[0];
        *from = slot->address;
        if (error != NET_ERROR_WOULD_BLOCK) {
            memcpy(bytes, region->data, *received);
            return error;
        }
        if (netclient_wait(socket, NET_STATE_READABLE) == 0) {
            return NET_ERROR_TIMED_OUT;
        }
    }
}

uint32_t netclient_look_up(NetSocket *lookup, const char *name, const NetAddress *address)
{
    NetSlot *slot = netclient_slot(NET_OP_LOOK_UP, NULL);

    *lookup = (NetSocket) {0};
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[3] = (uint32_t) (uintptr_t) lookup;
    if (address != NULL) {
        slot->address = *address;
    } else {
        slot->data_length = (uint32_t) strlen(name);
        memcpy(region->data, name, slot->data_length);
    }

    uint32_t error = ask(slot, NULL);

    lookup->number = slot->results[0];

    return error;
}

uint32_t netclient_found(NetSocket *lookup, NetFound *found)
{
    if (netclient_wait(lookup, NET_STATE_READABLE | NET_STATE_FAILED) == 0) {
        return NET_ERROR_TIMED_OUT;
    }

    NetSlot *slot = netclient_slot(NET_OP_RECEIVE, lookup);

    slot->data_length = sizeof(*found);

    uint32_t error = ask(slot, lookup);

    memcpy(found, region->data, sizeof(*found));

    return error;
}
