/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network process's server (components/tcpip/server.c, ADR-698) over a
 * stack of the test's own, which does nothing but say what it was asked.
 */

#include "host_test.h"
#include "network.h"
#include "server.h"
#include "stack.h"

#include <stdlib.h>
#include <string.h>

#define MANY 300U

struct StackSocket
{
    void *owner;
    StackState now;
};

static NetRegion region;
static uint32_t notified;
static uint32_t woken;
static bool no_memory;
/* The door's function called last, and what it was given. */
static const char *called;
static uint32_t given[4];
static NetAddress given_address;
static bool addressed;
static uint32_t open_sockets;
/* The server's memory. With no socket all it keeps is the table of places. */
static uint32_t pieces_out;
static StackSocket *latest;
static uint32_t sequence;

static void notify(void)
{
    notified++;
}

void stack_wake(void)
{
    woken++;
}

void *stack_take(uint32_t size)
{
    if (no_memory) {
        return NULL;
    }
    pieces_out++;

    return malloc(size);
}

void stack_give(void *memory)
{
    pieces_out--;
    free(memory);
}

static uint32_t note(const char *function, uint32_t first, uint32_t second, uint32_t third)
{
    called = function;
    given[0] = first;
    given[1] = second;
    given[2] = third;
    addressed = false;

    return 0;
}

static StackSocket *new_socket(void *owner)
{
    StackSocket *socket = calloc(1, sizeof(*socket));

    socket->owner = owner;
    open_sockets++;
    latest = socket;

    return socket;
}

uint32_t stack_open(uint32_t family, uint32_t kind, uint32_t protocol, void *owner,
                    StackSocket **out)
{
    note("open", family, kind, protocol);
    if (family != NET_FAMILY_IPV4) {
        return NET_ERROR_FAMILY;
    }
    *out = new_socket(owner);

    return 0;
}

void stack_close(StackSocket *socket)
{
    called = "close";
    open_sockets--;
    free(socket);
}

uint32_t stack_bind(StackSocket *socket, const NetAddress *address)
{
    (void) socket;
    given_address = *address;

    return note("bind", 0, 0, 0);
}

uint32_t stack_listen(StackSocket *socket, uint32_t backlog)
{
    (void) socket;

    return note("listen", backlog, 0, 0);
}

uint32_t stack_accept(StackSocket *socket, void *owner, StackSocket **out, NetAddress *peer)
{
    note("accept", 0, 0, 0);
    if ((socket->now.state & NET_STATE_READABLE) == 0) {
        return NET_ERROR_WOULD_BLOCK;
    }
    socket->now.state = 0;
    *out = new_socket(owner);
    (*out)->now.state = NET_STATE_CONNECTED;
    peer->port = 1234;

    return 0;
}

uint32_t stack_connect(StackSocket *socket, const NetAddress *address)
{
    given_address = *address;
    socket->now.state = NET_STATE_CONNECTING;
    note("connect", 0, 0, 0);

    return NET_ERROR_IN_PROGRESS;
}

uint32_t stack_send(StackSocket *socket, const void *bytes, uint32_t length, uint32_t flags,
                    const NetAddress *to, uint32_t *sent)
{
    (void) socket;
    note("send", (uint32_t) ((const uint8_t *) bytes - region.data), length, flags);
    if (to != NULL) {
        given_address = *to;
        addressed = true;
    }
    *sent = length / 2U;

    return 0;
}

uint32_t stack_receive(StackSocket *socket, void *bytes, uint32_t size, uint32_t *flags,
                       NetAddress *from, uint32_t *received)
{
    (void) socket;
    note("receive", (uint32_t) ((uint8_t *) bytes - region.data), size, *flags);
    *flags = NET_FLAG_TRUNCATED;
    from->port = 4321;
    *received = 7;

    return 0;
}

uint32_t stack_shutdown(StackSocket *socket, uint32_t how)
{
    (void) socket;

    return note("shutdown", how, 0, 0);
}

uint32_t stack_name(StackSocket *socket, bool peer, NetAddress *address)
{
    (void) socket;
    address->port = peer ? 2 : 1;

    return note("name", peer, 0, 0);
}

uint32_t stack_set_option(StackSocket *socket, net_option_t option, const int32_t values[2])
{
    (void) socket;

    return note("set", option, (uint32_t) values[0], (uint32_t) values[1]);
}

uint32_t stack_get_option(StackSocket *socket, net_option_t option, int32_t values[2])
{
    (void) socket;
    values[0] = 11;
    values[1] = 12;

    return note("get", option, 0, 0);
}

void stack_state(StackSocket *socket, StackState *out)
{
    *out = socket->now;
}

static bool connected;
static uint32_t trouble;
static NetConfiguration configured;

bool network_connected(void)
{
    return connected;
}

uint32_t network_error(void)
{
    return trouble;
}

void network_status(NetStatus *out)
{
    *out = (NetStatus) {.card = 1, .driver_starts = 5};
}

uint32_t network_configure(uint32_t from, const NetConfiguration *to)
{
    configured = *to;
    note("configure", from, 0, 0);

    return from > NET_FROM_LEASE ? NET_ERROR_NOT_SUPPORTED : 0;
}

static void begin(void)
{
    memset(&region, 0xEE, sizeof(region));
    region.head.starts = 6;
    connected = false;
    trouble = 0;
    notified = 0;
    woken = 0;
    no_memory = false;
    open_sockets = 0;
    pieces_out = 0;
    sequence = 0xFFFFFFF0U;
    server_start(&region, notify);
}

static NetSlot *put(uint32_t at, uint32_t op, uint32_t socket)
{
    NetSlot *slot = &region.head.slot[at];

    memset(slot, 0, sizeof(*slot));
    slot->op = op;
    slot->socket = socket;
    /* What a request before it left there. */
    slot->results[0] = 0xDEADU;
    slot->results[1] = 0xDEADU;
    slot->report.stamp = 0xDEADU;
    slot->sequence = sequence++;
    slot->state = NET_SLOT_ASKED;

    return slot;
}

static NetSlot *ask(uint32_t op, uint32_t socket, uint32_t first, uint32_t second)
{
    NetSlot *slot = put(0, op, socket);

    slot->arguments[0] = first;
    slot->arguments[1] = second;
    called = "";
    server_serve();
    host_expect_u32("answered", slot->state, NET_SLOT_ANSWERED);
    slot->state = NET_SLOT_FREE;

    return slot;
}

static uint32_t open_one(uint32_t owner)
{
    NetSlot *slot = put(0, NET_OP_OPEN, 0);

    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[1] = NET_KIND_STREAM;
    slot->arguments[2] = 6;
    slot->arguments[3] = owner;
    server_serve();
    slot->state = NET_SLOT_FREE;

    return slot->error == 0 ? slot->results[0] : 0;
}

/* The next event, as the client takes it. */
static bool take_event(NetEvent *event)
{
    NetRegionHead *head = &region.head;

    if (head->event_head == head->event_tail) {
        return false;
    }
    *event = head->event[head->event_head % NET_EVENTS];
    head->event_head++;

    return true;
}

static void take_all_events(void)
{
    NetEvent event;

    while (take_event(&event)) {
    }
}

static void test_requests(void)
{
    NetEvent event;
    NetSlot *slot;

    begin();
    host_expect_u32("a region of its kind", region.head.magic, NET_REGION_MAGIC);
    host_expect_u32("served once more", region.head.starts, 7);

    uint32_t socket = open_one(77);

    host_expect_u32("the family", given[0], NET_FAMILY_IPV4);
    host_expect_u32("the kind", given[1], NET_KIND_STREAM);
    host_expect_u32("the protocol", given[2], 6);
    host_expect("a number", socket != 0);
    host_expect_u32("told of once", notified, 1);
    host_expect("with an event", take_event(&event));
    host_expect_u32("by the client's number", event.owner, 77);
    host_expect("and no more", !take_event(&event));

    slot = put(0, NET_OP_BIND, socket);
    slot->address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4, .port = 80};
    server_serve();
    host_expect_string("bind", called, "bind");
    host_expect_u32("with nothing to tell", slot->results[0] | slot->results[1], 0);
    host_expect_u32("its address", given_address.port, 80);

    ask(NET_OP_LISTEN, socket, 5, 0);
    host_expect_string("listen", called, "listen");
    host_expect_u32("its backlog", given[0], 5);

    slot = ask(NET_OP_CONNECT, socket, 0, 0);
    host_expect_string("connect", called, "connect");
    host_expect_u32("begun", slot->error, NET_ERROR_IN_PROGRESS);
    host_expect_u32("as its state says", slot->report.state, NET_STATE_CONNECTING);

    ask(NET_OP_SHUTDOWN, socket, NET_SHUTDOWN_BOTH, 0);
    host_expect_string("shutdown", called, "shutdown");
    host_expect_u32("which way", given[0], NET_SHUTDOWN_BOTH);

    host_expect_u32("its own name", ask(NET_OP_NAME, socket, 0, 0)->address.port, 1);
    host_expect_u32("the other's", ask(NET_OP_NAME, socket, 1, 0)->address.port, 2);

    slot = ask(NET_OP_SET_OPTION, socket, NetOptionLinger, 1);
    host_expect_string("an option set", called, "set");
    host_expect_u32("which", given[0], NetOptionLinger);
    host_expect_u32("to what", given[1], 1);

    slot = ask(NET_OP_GET_OPTION, socket, NetOptionLinger, 0);
    host_expect_string("an option read", called, "get");
    host_expect_u32("its first value", slot->results[0], 11);
    host_expect_u32("its second", slot->results[1], 12);

    host_expect_string("a state", (ask(NET_OP_STATE, socket, 0, 0), called), "");
    host_expect_u32("no such request", ask(99, socket, 0, 0)->error, NET_ERROR_NOT_SUPPORTED);

    slot = put(0, NET_OP_OPEN, 0);
    server_serve();
    host_expect_u32("a refused open", slot->error, NET_ERROR_FAMILY);
    host_expect_u32("of no socket", slot->report.stamp, 0);

    ask(NET_OP_CLOSE, socket, 0, 0);
    host_expect_string("close", called, "close");
    host_expect_u32("closed", open_sockets, 0);
    host_expect_u32("and forgotten", pieces_out, 1);
}

static void test_data(void)
{
    begin();

    uint32_t socket = open_one(1);
    NetSlot *slot = put(0, NET_OP_SEND, socket);

    slot->data_offset = 2U * NET_BLOCK_SIZE;
    slot->data_length = 100;
    slot->arguments[0] = NET_FLAG_URGENT;
    server_serve();
    host_expect_string("send", called, "send");
    host_expect_u32("from where", given[0], 2U * NET_BLOCK_SIZE);
    host_expect_u32("how much", given[1], 100);
    host_expect_u32("how", given[2], NET_FLAG_URGENT);
    host_expect_u32("what was taken", slot->results[0], 50);
    host_expect("to nobody by name", !addressed);

    slot = put(0, NET_OP_SEND, socket);
    slot->data_length = NET_AREA_SIZE;
    slot->address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4, .port = 53};
    server_serve();
    host_expect_u32("all of the area", given[1], NET_AREA_SIZE);
    host_expect_u32("to an address", given_address.port, 53);

    slot = put(0, NET_OP_RECEIVE, socket);
    slot->data_offset = NET_AREA_SIZE - 10U;
    slot->data_length = 10;
    slot->arguments[0] = NET_FLAG_PEEK;
    server_serve();
    host_expect_string("receive", called, "receive");
    host_expect_u32("to where", given[0], NET_AREA_SIZE - 10U);
    host_expect_u32("how much room", given[1], 10);
    host_expect_u32("how", given[2], NET_FLAG_PEEK);
    host_expect_u32("how much came", slot->results[0], 7);
    host_expect_u32("cut", slot->results[1], NET_FLAG_TRUNCATED);
    host_expect_u32("from whom", slot->address.port, 4321);

    static const uint32_t outside[][2] = {
        {NET_AREA_SIZE - 10U, 11}, {0, NET_AREA_SIZE + 1U}, {NET_AREA_SIZE + 1U, 0},
        {0xFFFFFFF0U, 0x20U},      {0x20U, 0xFFFFFFF0U},
    };

    for (uint32_t i = 0; i < 2U * sizeof(outside) / sizeof(outside[0]); i++) {
        slot = put(0, i % 2U == 0 ? NET_OP_SEND : NET_OP_RECEIVE, socket);
        slot->data_offset = outside[i / 2U][0];
        slot->data_length = outside[i / 2U][1];
        called = "";
        server_serve();
        host_expect_u32("out of the area", slot->error, NET_ERROR_INVALID);
        host_expect_string("which nobody touches", called, "");
    }
    ask(NET_OP_CLOSE, socket, 0, 0);
}

/* A number names one socket, for ever. */
static void test_numbers(void)
{
    uint32_t numbers[MANY];

    begin();

    uint32_t first = open_one(1);

    ask(NET_OP_CLOSE, first, 0, 0);

    uint32_t second = open_one(2);

    host_expect("another number in the same place", second != first && second != 0);
    host_expect_u32("the old one is nobody's", ask(NET_OP_STATE, first, 0, 0)->error,
                    NET_ERROR_NOT_SOCKET);
    host_expect_u32("closed once", ask(NET_OP_CLOSE, first, 0, 0)->error, NET_ERROR_NOT_SOCKET);
    host_expect_u32("the new one is", ask(NET_OP_STATE, second, 0, 0)->error, 0);
    host_expect_u32("0 is nobody's", ask(NET_OP_STATE, 0, 0, 0)->error, NET_ERROR_NOT_SOCKET);
    host_expect_u32("nor one never given", ask(NET_OP_STATE, 0x1FFFFU, 0, 0)->error,
                    NET_ERROR_NOT_SOCKET);
    ask(NET_OP_CLOSE, second, 0, 0);
    take_all_events();

    /* One place, used over and over, until its numbers begin again. */
    bool some = true;

    for (uint32_t i = 0; i < 0x10010U; i++) {
        uint32_t number = open_one(i);

        some = some && number != 0;
        ask(NET_OP_CLOSE, number, 0, 0);
        take_all_events();
    }
    host_expect("always a number", some);

    for (uint32_t i = 0; i < MANY; i++) {
        numbers[i] = open_one(i);
        host_expect("one more", numbers[i] != 0);
        for (uint32_t before = 0; before < i; before++) {
            if (numbers[before] == numbers[i]) {
                host_expect("not another's", false);
            }
        }
        take_all_events();
    }
    for (uint32_t i = 0; i < MANY; i++) {
        host_expect_u32("each still there", ask(NET_OP_CLOSE, numbers[i], 0, 0)->error, 0);
    }
    host_expect_u32("all closed", open_sockets, 0);
}

static void test_no_memory(void)
{
    begin();
    no_memory = true;
    host_expect_u32("no place", open_one(1), 0);
    host_expect_u32("says why", region.head.slot[0].error, NET_ERROR_NO_BUFFERS);
    no_memory = false;

    uint32_t socket = open_one(1);

    no_memory = true;
    host_expect_u32("a place and no socket", open_one(2), 0);
    host_expect_u32("the one there is", ask(NET_OP_STATE, socket, 0, 0)->error, 0);
    no_memory = false;
    ask(NET_OP_CLOSE, socket, 0, 0);
}

/* Several slots at once, in the order they were asked, through the sequence's end. */
static void test_order(void)
{
    begin();
    sequence = 0xFFFFFFFEU;

    uint32_t socket = open_one(1);
    static const uint32_t places[] = {9, 3, 12, 0};

    for (uint32_t i = 0; i < 4U; i++) {
        put(places[i], NET_OP_SHUTDOWN, socket)->arguments[0] = i;
    }
    notified = 0;
    server_serve();
    host_expect_u32("told of all four at once", notified, 1);
    for (uint32_t i = 1; i < 4U; i++) {
        host_expect("in the order asked", region.head.slot[places[i]].report.stamp ==
                                              region.head.slot[places[i - 1U]].report.stamp + 1U);
    }
    notified = 0;
    server_serve();
    host_expect_u32("nothing to tell", notified, 0);
    ask(NET_OP_CLOSE, socket, 0, 0);
}

/* The one waiting is taken, and told of by an event to its own owner. */
static void test_accept(void)
{
    NetEvent event;

    begin();

    uint32_t listening = open_one(1);
    StackSocket *native = latest;

    take_all_events();

    NetSlot *slot = put(0, NET_OP_ACCEPT, listening);

    server_serve();
    host_expect_u32("nobody waits", slot->error, NET_ERROR_WOULD_BLOCK);
    host_expect_u32("no socket for nobody", open_sockets, 1);
    host_expect("nor an event", !take_event(&event));

    native->now.state = NET_STATE_READABLE;
    slot = put(0, NET_OP_ACCEPT, listening);
    slot->arguments[3] = 42;
    server_serve();
    host_expect_u32("one does", slot->error, 0);
    host_expect_u32("who", slot->address.port, 1234);
    host_expect_u32("no other waits", slot->report.state, 0);
    host_expect("an event", take_event(&event));
    host_expect_u32("of the new one", event.owner, 42);
    host_expect_u32("which is connected", event.report.state, NET_STATE_CONNECTED);

    uint32_t accepted = slot->results[0];

    host_expect("with a number of its own", accepted != 0 && accepted != listening);
    ask(NET_OP_CLOSE, accepted, 0, 0);
    ask(NET_OP_CLOSE, listening, 0, 0);
    host_expect_u32("all closed", open_sockets, 0);
    host_expect_u32("and forgotten", pieces_out, 1);
}

static void change(StackSocket *socket, uint32_t state)
{
    socket->now.state = state;
    server_changed(socket->owner);
}

static void test_events(void)
{
    NetEvent event;
    NetEvent next;

    begin();

    uint32_t one = open_one(1);
    StackSocket *first = latest;
    uint32_t other = open_one(2);
    StackSocket *second = latest;

    take_all_events();
    notified = 0;
    woken = 0;
    change(first, NET_STATE_READABLE);
    host_expect_u32("main has something to do", woken, 1);
    server_serve();
    host_expect_u32("and tells the client", notified, 1);
    host_expect("with an event", take_event(&event));
    host_expect_u32("of that socket", event.owner, 1);
    host_expect_u32("and its state", event.report.state, NET_STATE_READABLE);

    server_changed(first->owner);
    server_serve();
    host_expect_u32("no change, no word", notified, 1);

    first->now.waiting = 100;
    server_changed(first->owner);
    server_serve();
    host_expect_u32("more to read is no change", notified, 1);

    first->now.error = NET_ERROR_RESET;
    server_changed(first->owner);
    server_serve();
    host_expect("an error is one", take_event(&next));
    host_expect_u32("which it says", next.report.error, NET_ERROR_RESET);
    host_expect("newer than the last", net_stamp_newer(next.report.stamp, event.report.stamp));
    host_expect("and not older", !net_stamp_newer(event.report.stamp, next.report.stamp));

    /* An answer tells the state too, and an event would only say it again. */
    change(first, NET_STATE_WRITABLE);
    NetSlot *slot = ask(NET_OP_STATE, one, 0, 0);
    host_expect_u32("told by an answer", slot->report.state, NET_STATE_WRITABLE);
    host_expect_u32("with how much there is", slot->report.waiting, 100);
    host_expect("and not again", !take_event(&next));

    change(second, NET_STATE_READABLE);
    change(first, NET_STATE_READABLE);
    change(second, NET_STATE_ENDED);
    server_serve();
    host_expect("the first to change", take_event(&event) && event.owner == 2);
    host_expect_u32("as it is by now", event.report.state, NET_STATE_ENDED);
    host_expect("then the other", take_event(&event) && event.owner == 1);
    host_expect("each once", !take_event(&event));

    /* The last of those that wait goes, and another comes behind the first. */
    uint32_t third = open_one(3);
    StackSocket *last = latest;

    take_all_events();
    change(first, 0);
    change(second, 0);
    put(0, NET_OP_CLOSE, other);
    /* The request is answered before anything is told. */
    put(1, NET_OP_CLOSE, 0);
    server_serve();
    host_expect("the one left", take_event(&event) && event.owner == 1);
    host_expect("no word of a closed one", !take_event(&event));

    change(first, NET_STATE_ENDED);
    change(last, NET_STATE_ENDED);
    ask(NET_OP_CLOSE, third, 0, 0);
    host_expect("the first of two", take_event(&event) && event.owner == 1);
    host_expect("alone", !take_event(&event));
    ask(NET_OP_CLOSE, one, 0, 0);
}

static void test_list(void)
{
    NetEvent event;
    uint32_t numbers[4];
    StackSocket *sockets[4];

    begin();
    for (uint32_t i = 0; i < 4U; i++) {
        numbers[i] = open_one(i);
        sockets[i] = latest;
    }
    take_all_events();
    for (uint32_t i = 0; i < 3U; i++) {
        change(sockets[i], NET_STATE_ENDED);
    }
    /* Told of by its answer, so out of the list's end, and the fourth comes after it. */
    put(0, NET_OP_CLOSE, numbers[2]);
    NetSlot *slot = put(1, NET_OP_OPEN, 0);
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[3] = 9;
    server_serve();
    host_expect("the first", take_event(&event) && event.owner == 0);
    host_expect("the second", take_event(&event) && event.owner == 1);
    host_expect("the one opened after", take_event(&event) && event.owner == 9);
    host_expect("and no more", !take_event(&event));
    ask(NET_OP_CLOSE, slot->results[0], 0, 0);
    ask(NET_OP_CLOSE, numbers[0], 0, 0);
    ask(NET_OP_CLOSE, numbers[1], 0, 0);
    ask(NET_OP_CLOSE, numbers[3], 0, 0);
    host_expect_u32("all forgotten", pieces_out, 1);
}

/* More changes than the ring has room for: none is lost, and each comes with the newest state. */
static void test_full_ring(void)
{
    static StackSocket *sockets[MANY];
    static uint32_t numbers[MANY];
    static uint32_t times[MANY];
    NetEvent event;
    uint32_t stamp = 0;
    uint32_t rounds = 0;
    bool newer = true;

    begin();
    memset(times, 0, sizeof(times));
    for (uint32_t i = 0; i < MANY; i++) {
        numbers[i] = open_one(i);
        sockets[i] = latest;
    }
    host_expect_u32("a full ring", region.head.event_tail - region.head.event_head, NET_EVENTS);
    host_expect("the server waits", region.head.events_wait != 0);
    notified = 0;
    server_serve();
    host_expect_u32("quietly", notified, 0);
    change(sockets[MANY - 1U], NET_STATE_READABLE);

    while (region.head.events_wait != 0) {
        region.head.events_wait = 0;
        while (take_event(&event)) {
            times[event.owner]++;
            newer = newer && net_stamp_newer(event.report.stamp, stamp);
            stamp = event.report.stamp;
        }
        server_serve();
        rounds++;
    }
    while (take_event(&event)) {
        times[event.owner]++;
    }
    host_expect_u32("in three goes", rounds, (MANY - 1U) / NET_EVENTS);
    host_expect("each newer than the last", newer);
    host_expect_u32("the last one as it is by now", event.report.state, NET_STATE_READABLE);
    for (uint32_t i = 0; i < MANY; i++) {
        host_expect_u32("each once", times[i], 1);
        ask(NET_OP_CLOSE, numbers[i], 0, 0);
    }
}

/* What is asked of the network itself, and told of it, with no socket. */
static void test_network(void)
{
    NetEvent event;
    NetStatus status;
    NetConfiguration wanted = {.prefix = 24};

    begin();

    NetSlot *slot = put(0, NET_OP_STATUS, 0);

    slot->data_offset = 100;
    slot->data_length = sizeof(status);
    server_serve();
    memcpy(&status, region.data + 100, sizeof(status));
    host_expect_u32("a status", slot->error, 0);
    host_expect_u32("the network's", status.driver_starts, 5);
    host_expect_u32("which is not there yet", slot->report.state, 0);

    uint32_t stamp = slot->report.stamp;

    connected = true;
    trouble = NET_ERROR_IN_USE;
    slot = put(0, NET_OP_STATUS, 0);
    slot->data_length = sizeof(status);
    server_serve();
    host_expect_u32("or is", slot->report.state, NET_STATE_CONNECTED);
    host_expect_u32("with what is wrong with it", slot->report.error, NET_ERROR_IN_USE);
    host_expect("as is known from then on", net_stamp_newer(slot->report.stamp, stamp));
    connected = false;
    trouble = 0;
    slot = put(0, NET_OP_STATUS, 0);
    slot->data_length = sizeof(status) - 1U;
    server_serve();
    host_expect_u32("no room for it", slot->error, NET_ERROR_INVALID);

    slot = put(0, NET_OP_CONFIGURE, 0);
    slot->arguments[0] = NET_FROM_FIXED;
    slot->data_offset = 8;
    slot->data_length = sizeof(wanted);
    memcpy(region.data + 8, &wanted, sizeof(wanted));
    server_serve();
    host_expect_string("an address given", called, "configure");
    host_expect_u32("as it was asked", configured.prefix, 24);
    host_expect_u32("and answered", slot->error, 0);
    host_expect("with the network as it is then", slot->report.stamp != 0);
    slot = put(0, NET_OP_CONFIGURE, 0);
    slot->arguments[0] = NET_FROM_FIXED;
    slot->data_length = sizeof(wanted) - 1U;
    called = "";
    server_serve();
    host_expect_u32("half a configuration", slot->error, NET_ERROR_INVALID);
    host_expect_string("which nobody uses", called, "");
    ask(NET_OP_CONFIGURE, 0, NET_FROM_NOWHERE, 0);
    host_expect_string("one from nowhere needs none", called, "configure");
    host_expect_u32("nor takes any", configured.prefix, 0);
    called = "";
    ask(NET_OP_CONFIGURE, 0, NET_FROM_LEASE, 0);
    host_expect_string("nor does a lease", called, "configure");

    server_network_changed();
    server_serve();
    host_expect("told that there is no network",
                take_event(&event) && event.owner == NET_OWNER_NETWORK && event.report.state == 0);
    connected = true;
    notified = 0;
    woken = 0;
    server_network_changed();
    host_expect_u32("main has something to do", woken, 1);
    server_serve();
    host_expect_u32("the client is told", notified, 1);
    host_expect("with an event", take_event(&event));
    host_expect_u32("of nobody's socket", event.owner, NET_OWNER_NETWORK);
    host_expect_u32("that there is a network", event.report.state, NET_STATE_CONNECTED);
    host_expect_u32("with nothing wrong", event.report.error, 0);
    host_expect("with a stamp", event.report.stamp != 0);
    server_serve();
    host_expect("once", !take_event(&event));

    connected = false;
    trouble = NET_ERROR_IN_USE;
    server_network_changed();
    server_serve();
    host_expect("or that there is none", take_event(&event) && event.report.state == 0);
    host_expect_u32("and why", event.report.error, NET_ERROR_IN_USE);

    server_not_yet(&region);
    host_expect("a region nobody serves", region.head.magic != NET_REGION_MAGIC);
}

static void test_stamps(void)
{
    host_expect("anything is newer than nothing", net_stamp_newer(0x80000001U, 0));
    host_expect("round the end", net_stamp_newer(3, 0xFFFFFFF0U));
    host_expect("and back", !net_stamp_newer(0xFFFFFFF0U, 3));
    host_expect("not than itself", !net_stamp_newer(5, 5));
}

void test_tcpip_server(void)
{
    test_requests();
    test_data();
    test_numbers();
    test_no_memory();
    test_order();
    test_accept();
    test_events();
    test_list();
    test_full_ring();
    test_network();
    test_stamps();
}
