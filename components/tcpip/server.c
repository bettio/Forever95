/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "server.h"

#include <stddef.h>
#include <string.h>

#include <stdbool.h>
#include <stdint.h>

#include "echo.h"
#include "names.h"
#include "network.h"
#include "own_card.h"
#include "sddf/util/fence.h"
#include "stack.h"

#define PLACES_AT_FIRST 16U
#define PLACES_MAX 0x10000U
#define NO_PLACE 0xFFFFFFFFU

/* A socket's number for the client: its place, and above it how often that has been used. */
#define NUMBER_USES_SHIFT 16U
#define NUMBER_PLACE_MASK 0xFFFFU

typedef struct Served Served;

/* A socket; or a name looked up, an echo request or a program's own card, which have a number and a
 * state as one does. */
struct Served
{
    StackSocket *socket;
    NameLookup *lookup;
    Echo *echo;
    OwnCard *own_card;
    uint32_t number;
    uint32_t owner;
    /* The last report of it, of which an event is told only what differs. */
    NetReport told;
    /* In the list of those to look at. */
    bool changed;
    Served *next_changed;
};

typedef struct
{
    Served *served;
    uint32_t uses;
    uint32_t next_free;
} Place;

static NetRegion *region;
static void (*notify_client)(void);
static uint32_t last_stamp;

static Place *places;
static uint32_t places_count;
static uint32_t first_free;

static Served *first_changed;
static Served *last_changed;
static bool network_changed;

void server_not_yet(NetRegion *with)
{
    with->head.magic = 0;
    THREAD_MEMORY_RELEASE();
}

void server_start(NetRegion *with, void (*notify)(void))
{
    region = with;
    notify_client = notify;
    last_stamp = 0;
    places = NULL;
    places_count = 0;
    first_free = NO_PLACE;
    first_changed = NULL;
    last_changed = NULL;
    /* So the first turn tells how the network is. */
    network_changed = true;

    uint32_t starts = region->head.starts;

    memset(&region->head, 0, sizeof(region->head));
    region->head.starts = starts + 1U;
    region->head.version = NET_REGION_VERSION;
    THREAD_MEMORY_RELEASE();
    region->head.magic = NET_REGION_MAGIC;
}

static bool more_places(void)
{
    uint32_t count = places_count != 0 ? places_count * 2U : PLACES_AT_FIRST;
    Place *more = count <= PLACES_MAX ? stack_take(count * sizeof(*more)) : NULL;

    if (more == NULL) {
        return false;
    }
    if (places != NULL) {
        memcpy(more, places, places_count * sizeof(*more));
        stack_give(places);
    }
    for (uint32_t i = places_count; i < count; i++) {
        more[i] = (Place) {.next_free = i + 1U < count ? i + 1U : NO_PLACE};
    }
    first_free = places_count;
    places = more;
    places_count = count;

    return true;
}

static Served *add(uint32_t owner)
{
    if (first_free == NO_PLACE && !more_places()) {
        return NULL;
    }

    Served *served = stack_take(sizeof(*served));

    if (served == NULL) {
        return NULL;
    }

    uint32_t at = first_free;
    Place *place = &places[at];

    first_free = place->next_free;
    /* Never 0, so that no socket has the number 0. */
    place->uses = place->uses % NUMBER_PLACE_MASK + 1U;
    place->served = served;
    *served = (Served) {.number = place->uses << NUMBER_USES_SHIFT | at, .owner = owner};

    return served;
}

static void remove_from_changed(Served *served)
{
    Served *before = NULL;

    if (!served->changed) {
        return;
    }
    for (Served *at = first_changed; at != served; at = at->next_changed) {
        before = at;
    }
    if (before != NULL) {
        before->next_changed = served->next_changed;
    } else {
        first_changed = served->next_changed;
    }
    if (last_changed == served) {
        last_changed = before;
    }
    served->changed = false;
}

static void forget(Served *served)
{
    uint32_t at = served->number & NUMBER_PLACE_MASK;

    remove_from_changed(served);
    places[at].served = NULL;
    places[at].next_free = first_free;
    first_free = at;
    stack_give(served);
}

static Served *find(uint32_t number)
{
    uint32_t at = number & NUMBER_PLACE_MASK;

    if (at >= places_count || places[at].served == NULL || places[at].served->number != number) {
        return NULL;
    }

    return places[at].served;
}

static void mark_changed(Served *served)
{
    if (served->changed) {
        return;
    }
    served->changed = true;
    served->next_changed = NULL;
    if (last_changed != NULL) {
        last_changed->next_changed = served;
    } else {
        first_changed = served;
    }
    last_changed = served;
}

void server_changed(void *owner)
{
    if (owner != NULL) {
        mark_changed(owner);
    }
    stack_wake();
}

void server_network_changed(void)
{
    network_changed = true;
    stack_wake();
}

static NetReport look_at_lookup(const NameLookup *lookup)
{
    uint32_t error;

    if (!names_over(lookup, &error)) {
        return (NetReport) {.state = NET_STATE_CONNECTING};
    }
    if (error != 0) {
        return (NetReport) {.state = NET_STATE_FAILED, .error = error};
    }

    return (NetReport) {.state = NET_STATE_READABLE, .waiting = sizeof(NetFound)};
}

static NetReport look(const Served *served)
{
    StackState now;

    if (served->lookup != NULL) {
        return look_at_lookup(served->lookup);
    }
    if (served->echo != NULL) {
        return (NetReport) {.state = echo_answered(served->echo) ? NET_STATE_READABLE
                                                                 : NET_STATE_CONNECTING};
    }
    if (served->own_card != NULL) {
        uint32_t waiting = own_card_waiting(served->own_card);

        return (NetReport) {.state = NET_STATE_BOUND | NET_STATE_WRITABLE |
                                     (waiting != 0 ? NET_STATE_READABLE : 0),
                            .waiting = waiting};
    }
    stack_state(served->socket, &now);

    return (NetReport) {.state = now.state, .error = now.error, .waiting = now.waiting};
}

static uint32_t next_stamp(void)
{
    last_stamp++;
    if (last_stamp == 0) {
        last_stamp = 1;
    }

    return last_stamp;
}

/* From here on this is what the client knows of the socket. */
static NetReport tell(Served *served, NetReport report)
{
    report.stamp = next_stamp();
    served->told = report;

    return report;
}

/* Whether there is room for an event, asking to be notified of some when there is none. */
static bool room_for_event(void)
{
    NetRegionHead *head = &region->head;

    if (head->event_tail - head->event_head < NET_EVENTS) {
        return true;
    }
    head->events_wait = 1;
    /* The client may have taken some before it saw that. */
    THREAD_MEMORY_RELEASE();

    return head->event_tail - head->event_head < NET_EVENTS;
}

static void add_event(uint32_t owner, NetReport report)
{
    NetRegionHead *head = &region->head;

    head->event[head->event_tail % NET_EVENTS] = (NetEvent) {.owner = owner, .report = report};
    THREAD_MEMORY_RELEASE();
    head->event_tail++;
}

/* What there is to know of the network itself. */
static NetReport tell_network(void)
{
    return (NetReport) {.stamp = next_stamp(), .state = network_state(), .error = network_error()};
}

static bool tell_changes(void)
{
    bool told = false;

    if (network_changed && room_for_event()) {
        add_event(NET_OWNER_NETWORK, tell_network());
        network_changed = false;
        told = true;
    }
    while (first_changed != NULL) {
        Served *served = first_changed;
        NetReport now = look(served);

        if (served->told.stamp == 0 || now.state != served->told.state ||
            now.error != served->told.error) {
            if (!room_for_event()) {
                break;
            }
            add_event(served->owner, tell(served, now));
            told = true;
        }
        remove_from_changed(served);
    }

    return told;
}

/* The request's part of the data area, or NULL when it reaches out of it. */
static uint8_t *data_of(const NetSlot *asked)
{
    if (asked->data_offset > NET_AREA_SIZE ||
        asked->data_length > NET_AREA_SIZE - asked->data_offset) {
        return NULL;
    }

    return region->data + asked->data_offset;
}

static uint32_t answer_open(const NetSlot *asked, NetSlot *slot)
{
    bool own_card = asked->arguments[1] == NET_KIND_FRAMES;

    if (asked->arguments[1] == NET_KIND_RAW) {
        return NET_ERROR_KIND;
    }
    if (own_card && !network_has_card()) {
        return NET_ERROR_DOWN;
    }

    Served *made = add(asked->arguments[3]);

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    uint32_t error = own_card ? own_card_open(made, &made->own_card)
                              : stack_open(asked->arguments[0], asked->arguments[1],
                                           asked->arguments[2], made, &made->socket);

    if (error != 0) {
        forget(made);
        return error;
    }
    slot->results[0] = made->number;
    mark_changed(made);

    return 0;
}

static uint32_t answer_look_up(const NetSlot *asked, NetSlot *slot)
{
    /* The client could write there meanwhile. */
    static char name[NET_NAME_SIZE];
    const uint8_t *data = data_of(asked);
    bool backwards = asked->address.family != 0;

    if (data == NULL || (!backwards && asked->data_length > sizeof(name))) {
        return NET_ERROR_INVALID;
    }
    if (asked->arguments[0] != NET_FAMILY_IPV4) {
        return NET_ERROR_FAMILY;
    }

    Served *made = add(asked->arguments[3]);

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    uint32_t error;

    if (backwards) {
        error = names_look_up_address(&asked->address, made, &made->lookup);
    } else {
        memcpy(name, data, asked->data_length);
        error = names_look_up(name, asked->data_length, made, &made->lookup);
    }
    if (error != 0) {
        forget(made);
        return error;
    }
    slot->results[0] = made->number;
    mark_changed(made);

    return 0;
}

static uint32_t answer_echo(const NetSlot *asked, NetSlot *slot)
{
    const uint8_t *data = data_of(asked);
    EchoWay way = {.steps = (uint8_t) asked->arguments[0],
                   .service = (uint8_t) asked->arguments[1],
                   .whole = asked->arguments[2] != 0};

    if (data == NULL) {
        return NET_ERROR_INVALID;
    }

    Served *made = add(asked->arguments[3]);

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    uint32_t error = echo_start(&asked->address, &way, data, asked->data_length, made, &made->echo);

    if (error != 0) {
        forget(made);
        return error;
    }
    slot->results[0] = made->number;
    mark_changed(made);

    return 0;
}

static uint32_t answer_found(const Served *served, const NetSlot *asked, NetSlot *slot)
{
    uint8_t *data = data_of(asked);
    NetReport now = look(served);

    if (data == NULL || asked->data_length < sizeof(NetFound)) {
        return NET_ERROR_INVALID;
    }
    if ((now.state & NET_STATE_READABLE) == 0) {
        return now.error != 0 ? now.error : NET_ERROR_WOULD_BLOCK;
    }
    memcpy(data, names_found(served->lookup), sizeof(NetFound));
    slot->results[0] = sizeof(NetFound);

    return 0;
}

static uint32_t answer_accept(Served *listening, const NetSlot *asked, NetSlot *slot)
{
    Served *made = add(asked->arguments[3]);

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }

    uint32_t error = stack_accept(listening->socket, made, &made->socket, &slot->address);

    if (error != 0) {
        forget(made);
        return error;
    }
    slot->results[0] = made->number;
    mark_changed(made);

    return 0;
}

static uint32_t answer_send(Served *served, const NetSlot *asked, NetSlot *slot)
{
    const uint8_t *data = data_of(asked);

    if (data == NULL) {
        return NET_ERROR_INVALID;
    }

    return stack_send(served->socket, data, asked->data_length, asked->arguments[0],
                      asked->address.family != 0 ? &asked->address : NULL, &slot->results[0]);
}

static uint32_t answer_receive(Served *served, const NetSlot *asked, NetSlot *slot)
{
    uint8_t *data = data_of(asked);
    uint32_t flags = asked->arguments[0];

    if (data == NULL) {
        return NET_ERROR_INVALID;
    }

    uint32_t error = stack_receive(served->socket, data, asked->data_length, &flags, &slot->address,
                                   &slot->results[0]);

    slot->results[1] = flags;

    return error;
}

static uint32_t answer_set_option(Served *served, const NetSlot *asked)
{
    int32_t values[2] = {(int32_t) asked->arguments[1], (int32_t) asked->arguments[2]};

    return stack_set_option(served->socket, (net_option_t) asked->arguments[0], values);
}

static uint32_t answer_get_option(Served *served, const NetSlot *asked, NetSlot *slot)
{
    int32_t values[2];
    uint32_t error = stack_get_option(served->socket, (net_option_t) asked->arguments[0], values);

    slot->results[0] = (uint32_t) values[0];
    slot->results[1] = (uint32_t) values[1];

    return error;
}

static uint32_t answer_for_lookup(const Served *served, const NetSlot *asked, NetSlot *slot)
{
    switch (asked->op) {
    case NET_OP_RECEIVE:
        return answer_found(served, asked, slot);
    case NET_OP_STATE:
        return 0;
    default:
        return NET_ERROR_NOT_SUPPORTED;
    }
}

static uint32_t answer_for_echo(const Served *served, const NetSlot *asked, NetSlot *slot)
{
    uint8_t *data = data_of(asked);

    switch (asked->op) {
    case NET_OP_RECEIVE:
        return data == NULL ? NET_ERROR_INVALID
                            : echo_take(served->echo, data, asked->data_length, &slot->address,
                                        slot->results);
    case NET_OP_STATE:
        return 0;
    default:
        return NET_ERROR_NOT_SUPPORTED;
    }
}

static uint32_t answer_for_own_card(const Served *served, const NetSlot *asked, NetSlot *slot)
{
    uint8_t *data = data_of(asked);

    switch (asked->op) {
    case NET_OP_SEND:
        slot->results[0] = asked->data_length;
        return data == NULL ? NET_ERROR_INVALID
                            : own_card_send(served->own_card, data, asked->data_length);
    case NET_OP_RECEIVE:
        if (data == NULL) {
            return NET_ERROR_INVALID;
        }
        slot->results[0] = own_card_receive(served->own_card, data, asked->data_length);
        slot->results[1] = slot->results[0] > asked->data_length ? NET_FLAG_TRUNCATED : 0;
        if (slot->results[0] > asked->data_length) {
            slot->results[0] = asked->data_length;
        }
        return slot->results[0] != 0 ? 0 : NET_ERROR_WOULD_BLOCK;
    case NET_OP_NAME:
        slot->address =
            (NetAddress) {.family = NET_FAMILY_ETHERNET, .length = OWN_CARD_ADDRESS_SIZE};
        memcpy(slot->address.bytes, own_card_address(served->own_card), OWN_CARD_ADDRESS_SIZE);
        return 0;
    case NET_OP_STATE:
        return 0;
    default:
        return NET_ERROR_NOT_SUPPORTED;
    }
}

static uint32_t answer_for(Served *served, const NetSlot *asked, NetSlot *slot)
{
    if (served->own_card != NULL) {
        return answer_for_own_card(served, asked, slot);
    }
    if (served->lookup != NULL) {
        return answer_for_lookup(served, asked, slot);
    }
    if (served->echo != NULL) {
        return answer_for_echo(served, asked, slot);
    }

    switch (asked->op) {
    case NET_OP_BIND:
        return stack_bind(served->socket, &asked->address);
    case NET_OP_LISTEN:
        return stack_listen(served->socket, asked->arguments[0]);
    case NET_OP_ACCEPT:
        return answer_accept(served, asked, slot);
    case NET_OP_CONNECT:
        return stack_connect(served->socket, &asked->address);
    case NET_OP_SEND:
        return answer_send(served, asked, slot);
    case NET_OP_RECEIVE:
        return answer_receive(served, asked, slot);
    case NET_OP_SHUTDOWN:
        return stack_shutdown(served->socket, asked->arguments[0]);
    case NET_OP_NAME:
        return stack_name(served->socket, asked->arguments[0] != 0, &slot->address);
    case NET_OP_SET_OPTION:
        return answer_set_option(served, asked);
    case NET_OP_GET_OPTION:
        return answer_get_option(served, asked, slot);
    case NET_OP_STATE:
        return 0;
    default:
        return NET_ERROR_NOT_SUPPORTED;
    }
}

static uint32_t answer_status(const NetSlot *asked, NetSlot *slot)
{
    uint8_t *data = data_of(asked);
    NetStatus status;

    if (data == NULL || asked->data_length < sizeof(status)) {
        return NET_ERROR_INVALID;
    }
    network_status(&status);
    memcpy(data, &status, sizeof(status));
    slot->results[0] = sizeof(status);

    return 0;
}

static uint32_t answer_configure(const NetSlot *asked)
{
    const uint8_t *data = data_of(asked);
    NetConfiguration configuration;

    memset(&configuration, 0, sizeof(configuration));
    if (asked->arguments[0] == NET_FROM_FIXED || asked->data_length != 0) {
        if (data == NULL || asked->data_length < sizeof(configuration)) {
            return NET_ERROR_INVALID;
        }
        memcpy(&configuration, data, sizeof(configuration));
    }

    return network_configure(asked->arguments[0], &configuration);
}

static uint32_t answer_for_socket(const NetSlot *asked, NetSlot *slot)
{
    Served *served = find(asked->socket);

    if (served == NULL) {
        return NET_ERROR_NOT_SOCKET;
    }
    if (asked->op == NET_OP_CLOSE) {
        if (served->lookup != NULL) {
            names_end(served->lookup);
        } else if (served->echo != NULL) {
            echo_end(served->echo);
        } else if (served->own_card != NULL) {
            own_card_close(served->own_card);
        } else {
            stack_close(served->socket, asked->arguments[0] != 0);
        }
        forget(served);
        return 0;
    }

    uint32_t error = answer_for(served, asked, slot);

    slot->report = tell(served, look(served));

    return error;
}

static void answer(NetSlot *slot)
{
    /* Read once: the client could write there meanwhile. */
    const NetSlot asked = *slot;

    memset(slot->results, 0, sizeof(slot->results));
    memset(&slot->report, 0, sizeof(slot->report));

    switch (asked.op) {
    case NET_OP_OPEN:
        slot->error = answer_open(&asked, slot);
        break;
    case NET_OP_LOOK_UP:
        slot->error = answer_look_up(&asked, slot);
        break;
    case NET_OP_ECHO:
        slot->error = answer_echo(&asked, slot);
        break;
    case NET_OP_STATUS:
        slot->error = answer_status(&asked, slot);
        slot->report = tell_network();
        break;
    case NET_OP_CONFIGURE:
        slot->error = answer_configure(&asked);
        slot->report = tell_network();
        break;
    default:
        slot->error = answer_for_socket(&asked, slot);
        break;
    }
}

/*
 * The asked slot with the lowest sequence number that is not worked out yet,
 * or NULL: requests are answered as asked.
 */
static NetSlot *next_asked(const bool *worked_out)
{
    NetSlot *next = NULL;

    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        NetSlot *slot = &region->head.slot[i];

        if (slot->state == NET_SLOT_ASKED && !worked_out[i] &&
            (next == NULL || (int32_t) (slot->sequence - next->sequence) < 0)) {
            next = slot;
        }
    }
    THREAD_MEMORY_ACQUIRE();

    return next;
}

/*
 * A program that has sent something to its own machine may look for it at once,
 * and on Windows 95 finds it there (Q114SEL something_there). So the client has
 * an answer only when the stack has done what the request set going, and what
 * that changed is told before it.
 */
void server_serve(void)
{
    bool worked_out[NET_SLOTS] = {false};
    NetSlot *slot;
    bool anything = false;

    while ((slot = next_asked(worked_out)) != NULL) {
        answer(slot);
        worked_out[slot - region->head.slot] = true;
        anything = true;
    }
    if (anything) {
        stack_settle();
    }
    anything = tell_changes() || anything;
    THREAD_MEMORY_RELEASE();
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        if (worked_out[i]) {
            region->head.slot[i].state = NET_SLOT_ANSWERED;
        }
    }
    if (anything) {
        notify_client();
    }
}
