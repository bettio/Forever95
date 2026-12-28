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
#include "lookup.h"
#include "names.h"
#include "network.h"
#include "own_card.h"
#include "server.h"
#include "stack.h"

#include <stdlib.h>
#include <string.h>

#define MANY 300U

struct StackSocket
{
    void *owner;
    StackState now;
    bool raw;
};

static NetRegion region;
static uint32_t notified;
static uint32_t woken;
static uint32_t settled;
static uint32_t state_as_settled;
static void *changes_as_it_settles;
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

/* The stack's work after a request: what it changed, and what the client could see till then. */
void stack_settle(void)
{
    settled++;
    state_as_settled = region.head.slot[0].state;
    if (changes_as_it_settles != NULL) {
        server_changed(changes_as_it_settles);
    }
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
    (*out)->raw = kind == NET_KIND_RAW;

    return 0;
}

void stack_close(StackSocket *socket, bool cut)
{
    called = cut ? "cut" : "close";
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

/* The names' sockets, which have no owner: the last question, and the answers on their way. */
static uint8_t question[LOOKUP_MESSAGE_SIZE];
static uint32_t question_length;
static uint32_t questions;
static uint32_t question_error;
static StackSocket *asking;
static uint8_t answer_bytes[LOOKUP_ANSWER_SIZE];
static uint32_t answer_length;
static StackSocket *answered;

void host_random(void *into, uint32_t size)
{
    static uint8_t next;

    for (uint32_t i = 0; i < size; i++) {
        ((uint8_t *) into)[i] = ++next;
    }
}

/* The echo requests' packets: the last that was sent, and those that came and wait. */
#define PACKETS 16U
#define PACKET_SIZE 256U
static uint8_t request[0x10000];
static uint32_t request_length;
static uint32_t request_error;
static struct
{
    uint8_t bytes[PACKET_SIZE];
    uint32_t length;
} packets[PACKETS];
static uint32_t packets_first;
static uint32_t packets_last;

static uint32_t receive_packet(uint8_t *bytes, uint32_t size, uint32_t flags, NetAddress *from,
                               uint32_t *received)
{
    if (packets_first == packets_last) {
        return NET_ERROR_WOULD_BLOCK;
    }
    *received = packets[packets_first].length < size ? packets[packets_first].length : size;
    memcpy(bytes, packets[packets_first].bytes, *received);
    *from = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4};
    memcpy(from->bytes, packets[packets_first].bytes + 12, 4);
    packets_first += (flags & NET_FLAG_PEEK) != 0 ? 0 : 1U;

    return 0;
}

uint32_t stack_send(StackSocket *socket, const void *bytes, uint32_t length, uint32_t flags,
                    const NetAddress *to, uint32_t *sent)
{
    if (socket->raw) {
        memcpy(request, bytes, length);
        request_length = length;
        given_address = *to;
        *sent = length;
        return request_error;
    }
    if (socket->owner == NULL) {
        memcpy(question, bytes, length);
        question_length = length;
        questions++;
        asking = socket;
        given_address = *to;
        *sent = length;
        return question_error;
    }
    note("send", (uint32_t) ((const uint8_t *) bytes - region.data), length, flags);
    if (to != NULL) {
        given_address = *to;
        addressed = true;
    }
    *sent = length / 2U;

    return 0;
}

static const NetAddress name_server = {
    .family = NET_FAMILY_IPV4, .length = 4, .port = 53, .bytes = {10, 0, 0, 2}};

uint32_t stack_receive(StackSocket *socket, void *bytes, uint32_t size, uint32_t *flags,
                       NetAddress *from, uint32_t *received)
{
    if (socket->raw) {
        return receive_packet(bytes, size, *flags, from, received);
    }
    if (socket->owner == NULL) {
        if (answered != socket) {
            return NET_ERROR_WOULD_BLOCK;
        }
        answered = NULL;
        *from = name_server;
        *received = answer_length < size ? answer_length : size;
        memcpy(bytes, answer_bytes, *received);
        return 0;
    }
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
    if (socket->raw) {
        out->waiting = packets_first != packets_last ? packets[packets_first].length : 0;
    }
}

static uint32_t network_is;
static uint32_t trouble;
static NetConfiguration configured;

static bool has_card;

bool network_has_card(void)
{
    return has_card;
}

uint32_t network_state(void)
{
    return network_is;
}

uint32_t network_error(void)
{
    return trouble;
}

void network_status(NetStatus *out)
{
    *out = (NetStatus) {.card = 1, .driver_starts = 5, .now = {.name_servers = {name_server}}};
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
    network_is = NET_STATE_CONNECTING;
    trouble = 0;
    no_memory = false;
    open_sockets = 0;
    pieces_out = 0;
    questions = 0;
    question_error = 0;
    answered = NULL;
    sequence = 0xFFFFFFF0U;
    server_start(&region, notify);
    names_start(server_changed);
    /* The network's own event, which test_network() looks at. */
    server_serve();
    region.head.event_head = region.head.event_tail;
    notified = 0;
    woken = 0;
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
    host_expect_string("closed as it is asked", called, "close");
    ask(NET_OP_CLOSE, open_one(3), 1, 0);
    host_expect_string("or cut", called, "cut");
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

/* The client sees no answer before the stack is done with the request, and then all of it at once.
 */
static void test_settled(void)
{
    NetEvent event;

    begin();

    uint32_t socket = open_one(1);
    StackSocket *other = (open_one(2), latest);

    take_all_events();
    notified = 0;
    settled = 0;
    other->now.state = NET_STATE_READABLE;
    changes_as_it_settles = other->owner;
    (void) ask(NET_OP_SEND, socket, 0, 0);
    changes_as_it_settles = NULL;
    host_expect_u32("the stack had its turn", settled, 1);
    host_expect_u32("with no answer to see yet", state_as_settled, NET_SLOT_ASKED);
    host_expect("what it changed is told", take_event(&event));
    host_expect_u32("of the other", event.owner, 2);
    host_expect_u32("which has something", event.report.state, NET_STATE_READABLE);
    host_expect_u32("all in one go", notified, 1);

    server_serve();
    host_expect_u32("no turn for nothing", settled, 1);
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
    server_start(&region, notify);
    server_serve();
    host_expect_u32("the client is told at once", notified, 1);
    host_expect("of the network", take_event(&event) && event.owner == NET_OWNER_NETWORK);
    host_expect_u32("how it is", event.report.state, NET_STATE_CONNECTING);
    server_serve();
    host_expect("which is no news then", !take_event(&event));

    NetSlot *slot = put(0, NET_OP_STATUS, 0);

    slot->data_offset = 100;
    slot->data_length = sizeof(status);
    server_serve();
    memcpy(&status, region.data + 100, sizeof(status));
    host_expect_u32("a status", slot->error, 0);
    host_expect_u32("the network's", status.driver_starts, 5);
    host_expect_u32("which is not there yet", slot->report.state, NET_STATE_CONNECTING);

    uint32_t stamp = slot->report.stamp;

    network_is = NET_STATE_CONNECTED;
    trouble = NET_ERROR_IN_USE;
    slot = put(0, NET_OP_STATUS, 0);
    slot->data_length = sizeof(status);
    server_serve();
    host_expect_u32("or is", slot->report.state, NET_STATE_CONNECTED);
    host_expect_u32("with what is wrong with it", slot->report.error, NET_ERROR_IN_USE);
    host_expect("as is known from then on", net_stamp_newer(slot->report.stamp, stamp));
    network_is = NET_STATE_FAILED;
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
    host_expect_u32("which has no more of the last one", configured.prefix, 0);
    slot = put(0, NET_OP_CONFIGURE, 0);
    slot->arguments[0] = NET_FROM_LEASE;
    slot->data_length = sizeof(wanted);
    memcpy(region.data, &wanted, sizeof(wanted));
    server_serve();
    host_expect_u32("but it may have one", configured.prefix, 24);
    slot = put(0, NET_OP_CONFIGURE, 0);
    slot->arguments[0] = NET_FROM_LEASE;
    slot->data_length = 1;
    called = "";
    server_serve();
    host_expect_u32("a whole one", slot->error, NET_ERROR_INVALID);
    host_expect_string("or none", called, "");

    server_network_changed();
    server_serve();
    host_expect("told that there is no network", take_event(&event) &&
                                                     event.owner == NET_OWNER_NETWORK &&
                                                     event.report.state == NET_STATE_FAILED);
    network_is = NET_STATE_CONNECTED;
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

    network_is = NET_STATE_FAILED;
    trouble = NET_ERROR_IN_USE;
    server_network_changed();
    server_serve();
    host_expect("or that there is none",
                take_event(&event) && event.report.state == NET_STATE_FAILED);
    host_expect_u32("and why", event.report.error, NET_ERROR_IN_USE);

    server_not_yet(&region);
    host_expect("a region nobody serves", region.head.magic != NET_REGION_MAGIC);
}

/* A name asked for, its request answered; its number, or 0. */
static uint32_t look_up(const char *name, uint32_t owner)
{
    NetSlot *slot = put(0, NET_OP_LOOK_UP, 0);

    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[3] = owner;
    slot->data_offset = 50;
    slot->data_length = (uint32_t) strlen(name);
    memcpy(region.data + 50, name, slot->data_length);
    server_serve();
    slot->state = NET_SLOT_FREE;
    (void) names_serve();

    return slot->error == 0 ? slot->results[0] : 0;
}

/* The answer to the last question, on its way: no more than its head, or with an address behind. */
static void answer_as(uint32_t code, uint8_t last)
{
    uint8_t record[] = {0xC0, 12, 0, 1, 0, 1, 0, 0, 0, 9, 0, 4, 192, 0, 2, last};

    memcpy(answer_bytes, question, question_length);
    answer_length = question_length;
    answer_bytes[2] = 0x81;
    answer_bytes[3] = (uint8_t) (0x80U | code);
    if (code == 0) {
        answer_bytes[7] = 1;
        memcpy(answer_bytes + answer_length, record, sizeof(record));
        answer_length += sizeof(record);
    }
    answered = asking;
}

static void test_names(void)
{
    NetEvent event;
    NetFound found;
    NetSlot *slot;

    begin();
    uint32_t number = look_up("a.example", 70);

    host_expect("a name being looked up has a number", number != 0);
    host_expect_u32("and a socket of its own", open_sockets, 1);
    host_expect_u32("by which it is asked for at once", questions, 1);
    host_expect("of the network's server", memcmp(&given_address, &name_server, 24) == 0);
    host_expect("with a number of chance", question[1] != 0 && question[0] == question[1] + 1U);
    host_expect("the client hears of it", take_event(&event) && event.owner == 70);
    host_expect_u32("that it is under way", event.report.state, NET_STATE_CONNECTING);
    slot = put(0, NET_OP_RECEIVE, number);
    slot->data_length = sizeof(found);
    server_serve();
    host_expect_u32("with nothing to take yet", slot->error, NET_ERROR_WOULD_BLOCK);

    woken = 0;
    server_changed(NULL);
    host_expect_u32("what comes for it wakes main", woken, 1);
    server_serve();
    host_expect("and nobody else", !take_event(&event));
    answer_as(0, 77);
    (void) names_serve();
    host_expect_u32("with the answer its socket is closed", open_sockets, 0);
    server_serve();
    host_expect("which is told", take_event(&event) && event.owner == 70);
    host_expect("as something to take", event.report.state == NET_STATE_READABLE &&
                                            event.report.error == 0 &&
                                            event.report.waiting == sizeof(found));
    slot = put(0, NET_OP_RECEIVE, number);
    slot->data_offset = 1000;
    slot->data_length = sizeof(found) - 1U;
    server_serve();
    host_expect_u32("by whoever has room for it", slot->error, NET_ERROR_INVALID);
    slot = put(0, NET_OP_RECEIVE, number);
    slot->data_offset = 1000;
    slot->data_length = sizeof(found);
    server_serve();
    host_expect_u32("then it is there", slot->error, 0);
    host_expect_u32("whole", slot->results[0], sizeof(found));
    memcpy(&found, region.data + 1000, sizeof(found));
    host_expect_string("with its name", found.name, "a.example");
    host_expect("and its address", found.count == 1 && found.addresses[0].bytes[3] == 77);
    host_expect_u32("it can do nothing else", ask(NET_OP_SEND, number, 0, 0)->error,
                    NET_ERROR_NOT_SUPPORTED);
    host_expect_u32("but say how it is", ask(NET_OP_STATE, number, 0, 0)->report.state,
                    NET_STATE_READABLE);
    host_expect_u32("until it is closed", ask(NET_OP_CLOSE, number, 0, 0)->error, 0);
    host_expect_u32("then it is none", ask(NET_OP_STATE, number, 0, 0)->error,
                    NET_ERROR_NOT_SOCKET);
    host_expect_u32("and all memory is back but the table", pieces_out, 1);

    number = look_up("nobody.example", 71);
    take_all_events();
    answer_as(3, 0);
    (void) names_serve();
    server_serve();
    host_expect("a name that is none", take_event(&event) &&
                                           event.report.state == NET_STATE_FAILED &&
                                           event.report.error == NET_ERROR_NO_SUCH_NAME);
    slot = put(0, NET_OP_RECEIVE, number);
    slot->data_length = sizeof(found);
    server_serve();
    host_expect_u32("has that alone to say", slot->error, NET_ERROR_NO_SUCH_NAME);
    (void) ask(NET_OP_CLOSE, number, 0, 0);

    /* Three at once, of which the middle one is given up. */
    uint32_t numbers[3];
    StackSocket *sockets[3];

    for (uint32_t i = 0; i < 3U; i++) {
        numbers[i] = look_up("many.example", 80U + i);
        sockets[i] = asking;
    }
    host_expect_u32("several are looked up at once", open_sockets, 3);
    (void) ask(NET_OP_CLOSE, numbers[1], 0, 0);
    host_expect_u32("one given up goes with its socket", open_sockets, 2);
    take_all_events();
    for (uint32_t i = 0; i < 3U; i += 2U) {
        questions = 0;
        asking = sockets[i];
        answer_as(0, (uint8_t) i);
        (void) names_serve();
        host_expect_u32("another's number is not its answer", open_sockets, i == 0 ? 2 : 1);
    }
    host_expect_u32("the rest go on", ask(NET_OP_STATE, numbers[0], 0, 0)->report.state,
                    NET_STATE_CONNECTING);
    (void) ask(NET_OP_CLOSE, numbers[2], 0, 0);
    (void) ask(NET_OP_CLOSE, numbers[0], 0, 0);
    host_expect_u32("until they are closed as well", open_sockets, 0);
    host_expect_u32("with nothing left", pieces_out, 1);
    host_expect("and nothing due", names_serve() == UINT64_MAX);
}

static void test_names_refused(void)
{
    NetEvent event;
    NetSlot *slot;

    begin();
    host_expect_u32("what is no name is refused at once", look_up("a..b", 1), 0);
    host_expect_u32("with the reason", region.head.slot[0].error, NET_ERROR_NO_SUCH_NAME);
    host_expect("and nothing is left", open_sockets == 0 && pieces_out == 1U && questions == 0);

    slot = put(0, NET_OP_LOOK_UP, 0);
    slot->arguments[0] = NET_FAMILY_IPV6;
    server_serve();
    host_expect_u32("other addresses are not looked for yet", slot->error, NET_ERROR_FAMILY);
    slot = put(0, NET_OP_LOOK_UP, 0);
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->data_length = NET_NAME_SIZE + 1U;
    server_serve();
    host_expect_u32("nor a name longer than any", slot->error, NET_ERROR_INVALID);
    slot = put(0, NET_OP_LOOK_UP, 0);
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->data_offset = NET_AREA_SIZE;
    slot->data_length = 1;
    server_serve();
    host_expect_u32("or one that is not there", slot->error, NET_ERROR_INVALID);

    slot = put(0, NET_OP_LOOK_UP, 0);
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->address = name_server;
    server_serve();
    (void) names_serve();
    host_expect_u32("an address may be asked for its name", slot->error, 0);
    host_expect("backwards", question[12] == 1 && question[13] == '2' && question[14] == 1);
    (void) ask(NET_OP_CLOSE, slot->results[0], 0, 0);

    /* This machine itself, and no network at all. */
    take_all_events();
    questions = 0;

    uint32_t number = look_up("localhost", 5);

    host_expect("this machine is found without a question",
                number != 0 && questions == 0 && open_sockets == 0);
    server_serve();
    host_expect("at once", take_event(&event) && event.report.state == NET_STATE_READABLE);
    (void) ask(NET_OP_CLOSE, number, 0, 0);
    question_error = NET_ERROR_UNREACHABLE;
    number = look_up("a.example", 6);
    take_all_events();
    server_serve();
    host_expect("without a way to the server it is over at once",
                take_event(&event) && event.report.state == NET_STATE_FAILED &&
                    event.report.error == NET_ERROR_NAME_LATER);
    host_expect_u32("after one try", questions, 1);
    (void) ask(NET_OP_CLOSE, number, 0, 0);
    question_error = 0;

    no_memory = true;
    host_expect_u32("without memory there is no lookup", look_up("a.example", 7), 0);
    host_expect_u32("as is said", region.head.slot[0].error, NET_ERROR_NO_BUFFERS);
    no_memory = false;
    host_expect("and nothing is left of it", open_sockets == 0 && pieces_out == 1U);
}

/* Asks 10.0.0.7 for an echo of some bytes. */
static uint32_t ask_echo(const char *bytes, uint32_t length, uint32_t owner)
{
    NetSlot *slot = put(0, NET_OP_ECHO, 0);

    slot->address = name_server;
    slot->address.bytes[3] = 7;
    slot->arguments[0] = 3;
    slot->arguments[1] = 0x10;
    slot->arguments[2] = 1;
    slot->arguments[3] = owner;
    slot->data_offset = 2 * NET_BLOCK_SIZE;
    slot->data_length = length;
    memcpy(region.data + slot->data_offset, bytes, length);
    packets_first = 0;
    packets_last = 0;
    server_serve();

    return slot->error == 0 ? slot->results[0] : 0;
}

static const uint8_t machine[4] = {10, 0, 0, 15};
static const uint8_t asked_machine[4] = {10, 0, 0, 7};

/* A packet that came to this machine, with an ICMP message, from @p options words of options on. */
static uint8_t *packet_came(const uint8_t from[4], uint32_t options, uint8_t type, uint8_t code,
                            const uint8_t *rest, uint32_t length)
{
    uint8_t *bytes = packets[packets_last].bytes;
    uint32_t header = 20U + 4U * options;

    memset(bytes, 0, PACKET_SIZE);
    bytes[0] = (uint8_t) (0x45U + options);
    bytes[1] = 0x20;
    bytes[8] = 61;
    bytes[9] = 1;
    memcpy(bytes + 12, from, 4);
    memcpy(bytes + 16, machine, 4);
    bytes[header] = type;
    bytes[header + 1U] = code;
    memcpy(bytes + header + 4U, rest, length);
    packets[packets_last].length = header + 4U + length;
    packets_last++;

    return bytes;
}

static NetSlot *take_echo(uint32_t number, uint32_t size)
{
    NetSlot *slot = put(0, NET_OP_RECEIVE, number);

    slot->data_offset = 0;
    slot->data_length = size;
    server_serve();

    return slot;
}

/* What a router tells of a packet: four bytes, and how the packet began. */
static uint8_t *told_of_request(void)
{
    static uint8_t told[4 + 28];

    memcpy(told + 4, request, 28);

    return told;
}

/* The same of a packet with one bit of the request's other, at a place of it. */
static const uint8_t *told_of_another(uint32_t at, uint8_t bit)
{
    uint8_t *told = told_of_request();

    told[4U + at] ^= bit;

    return told;
}

static void test_echo(void)
{
    uint8_t wrong[12];
    NetEvent event;
    uint32_t sum = 0;

    begin();

    uint32_t number = ask_echo("odd", 3, 31);

    host_expect("a request has a number", number != 0);
    host_expect("a raw socket carries it",
                given[1] == NET_KIND_RAW && given[2] == 1U && open_sockets == 1U);
    host_expect_u32("two headers and the bytes", request_length, 31);
    host_expect("an IPv4 header that says so",
                request[0] == 0x45 && request[1] == 0x10 && request[2] == 0 && request[3] == 31);
    host_expect("not to be cut, three routers at most, ICMP",
                request[6] == 0x40 && request[7] == 0 && request[8] == 3 && request[9] == 1);
    host_expect("to whom it is for", memcmp(request + 16, asked_machine, 4) == 0);
    host_expect("a request with its bytes",
                request[20] == 8 && request[21] == 0 && memcmp(request + 28, "odd", 3) == 0);
    for (uint32_t i = 20; i < 32U; i += 2U) {
        sum += (uint32_t) request[i] << 8 | (i + 1U < request_length ? request[i + 1U] : 0U);
    }
    host_expect_u32("whose checksum is right", (sum & 0xFFFFU) + (sum >> 16), 0xFFFF);
    host_expect("nobody has answered", take_event(&event) && event.owner == 31U &&
                                           event.report.state == NET_STATE_CONNECTING);
    host_expect_u32("so there is nothing to take", take_echo(number, 100)->error,
                    NET_ERROR_WOULD_BLOCK);

    /* What is somebody else's, or not whole. */
    memcpy(wrong, request + 24, 7);
    wrong[3] ^= 1U;
    packet_came(asked_machine, 0, 0, 0, wrong, 7);
    packet_came(asked_machine, 0, 8, 0, request + 24, 7);
    packet_came(asked_machine, 0, 5, 0, told_of_request(), 32);
    packet_came(asked_machine, 0, 0, 0, request + 24, 3);
    packet_came(asked_machine, 0, 3, 1, told_of_request(), 31);
    packet_came(machine, 0, 3, 1, told_of_request(), 32);
    /* A router's word on another request, and on a reply with the same number. */
    packet_came(asked_machine, 0, 3, 1, told_of_another(24, 1), 32);
    packet_came(asked_machine, 0, 3, 1, told_of_another(20, 8), 32);
    packets[packets_last].bytes[0] = 0x44;
    packets[packets_last].length = 19;
    packets_last++;
    host_expect_u32("none of these is an answer", ask(NET_OP_STATE, number, 0, 0)->report.state,
                    NET_STATE_CONNECTING);
    host_expect("and none stays", packets_first == packets_last);

    /* The answer, behind some options, among others. */
    packets_first = 0;
    packets_last = 0;
    packet_came(asked_machine, 0, 0, 0, wrong, 7);
    packet_came(asked_machine, 10, 0, 0, request + 24, 7);
    host_expect_u32("this is the answer", ask(NET_OP_STATE, number, 0, 0)->report.state,
                    NET_STATE_READABLE);

    NetSlot *slot = take_echo(number, 100);

    host_expect_u32("it is taken", slot->error, 0);
    host_expect("with its bytes", slot->results[0] == 3U && memcmp(region.data, "odd", 3) == 0);
    host_expect("what it was", NET_ECHO_TYPE(slot->results[1]) == NET_ECHO_REPLY &&
                                   NET_ECHO_SERVICE(slot->results[1]) == 0x20U &&
                                   NET_ECHO_STEPS(slot->results[1]) == 61U);
    host_expect("and whose", memcmp(slot->address.bytes, asked_machine, 4) == 0);
    host_expect_u32("once", take_echo(number, 100)->error, NET_ERROR_WOULD_BLOCK);
    packet_came(asked_machine, 0, 0, 0, request + 24, 7);
    slot = take_echo(number, 2);
    host_expect("as far as there is room", slot->error == 0 && slot->results[0] == 2U);
    host_expect_u32("nothing else can be asked of one", ask(NET_OP_BIND, number, 0, 0)->error,
                    NET_ERROR_NOT_SUPPORTED);
    (void) ask(NET_OP_CLOSE, number, 0, 0);
    host_expect("it goes with its socket", open_sockets == 0 && pieces_out == 1U);

    /* Those who could not pass it on. */
    static const uint8_t router[4] = {10, 0, 0, 1};
    static const uint8_t types[] = {NET_ECHO_UNREACHABLE, NET_ECHO_EXPIRED, NET_ECHO_BAD_HEADER};

    number = ask_echo("", 0, 32);
    for (uint32_t i = 0; i < 3U; i++) {
        packet_came(router, 0, types[i], 1, told_of_request(), 32);
        slot = take_echo(number, 100);
        host_expect("a router's word is an answer",
                    slot->error == 0 && NET_ECHO_TYPE(slot->results[1]) == types[i] &&
                        NET_ECHO_CODE(slot->results[1]) == 1U);
        host_expect("with none of the bytes",
                    slot->results[0] == 0 && memcmp(slot->address.bytes, router, 4) == 0);
    }
    slot = put(0, NET_OP_RECEIVE, number);
    slot->data_offset = NET_AREA_SIZE;
    slot->data_length = 1;
    server_serve();
    host_expect_u32("no room is refused", slot->error, NET_ERROR_INVALID);
    (void) ask(NET_OP_CLOSE, number, 0, 0);

    /* What cannot be sent at all. */
    static char much[NET_AREA_SIZE - 2U * NET_BLOCK_SIZE];

    request_error = NET_ERROR_UNREACHABLE;
    host_expect_u32("where there is no way", ask_echo("x", 1, 33), 0);
    host_expect_u32("that is said", region.head.slot[0].error, NET_ERROR_UNREACHABLE);
    request_error = NET_ERROR_WOULD_BLOCK;
    host_expect_u32("or no memory for the packet", ask_echo("x", 1, 33), 0);
    host_expect_u32("which is said", region.head.slot[0].error, NET_ERROR_NO_BUFFERS);
    request_error = 0;
    slot = put(0, NET_OP_ECHO, 0);
    slot->address = name_server;
    slot->data_offset = 0;
    slot->data_length = NET_AREA_SIZE;
    server_serve();
    host_expect_u32("more than a packet holds", slot->error, NET_ERROR_MESSAGE_SIZE);
    slot = put(0, NET_OP_ECHO, 0);
    slot->address.family = NET_FAMILY_IPV6;
    server_serve();
    host_expect_u32("an address of another family", slot->error, NET_ERROR_FAMILY);
    no_memory = true;
    host_expect_u32("no memory", ask_echo("x", 1, 33), 0);
    no_memory = false;
    host_expect("nothing is left of any", open_sockets == 0 && pieces_out == 1U);
    number = ask_echo(much, sizeof(much), 34);
    host_expect("a large one goes", number != 0 && request_length == sizeof(much) + 28U);
    (void) ask(NET_OP_CLOSE, number, 0, 0);

    slot = put(0, NET_OP_OPEN, 0);
    slot->arguments[0] = NET_FAMILY_IPV4;
    slot->arguments[1] = NET_KIND_RAW;
    server_serve();
    host_expect_u32("a raw socket is no program's", slot->error, NET_ERROR_KIND);
}

/* What went out by the card and into the stack, and whether the card takes all frames. */
static uint32_t frames_out;
static uint32_t frames_in;
static bool takes_all;

static void frame_out(const uint8_t *frame, uint32_t length)
{
    (void) frame;
    frames_out += length;
}

static void frame_in(const uint8_t *frame, uint32_t length)
{
    (void) frame;
    frames_in += length;
}

static void take_all(bool all)
{
    takes_all = all;
}

static uint32_t open_frames(uint32_t owner)
{
    NetSlot *slot = put(0, NET_OP_OPEN, 0);

    slot->arguments[1] = NET_KIND_FRAMES;
    slot->arguments[3] = owner;
    server_serve();
    slot->state = NET_SLOT_FREE;

    return slot->error == 0 ? slot->results[0] : 0;
}

/* Send a frame of @p length bytes to @p to; its bytes are where the client has them. */
static uint32_t send_frame(uint32_t number, const uint8_t to[6], uint32_t length)
{
    NetSlot *slot = put(0, NET_OP_SEND, number);

    slot->data_offset = NET_BLOCK_SIZE;
    slot->data_length = length;
    memset(region.data + NET_BLOCK_SIZE, 0x5A, length);
    memcpy(region.data + NET_BLOCK_SIZE, to, 6);
    frames_out = 0;
    frames_in = 0;
    server_serve();
    slot->state = NET_SLOT_FREE;

    return slot->error;
}

/* How long the frame is that @p number receives, into @p room bytes; its first byte in @p first. */
static uint32_t receive_frame(uint32_t number, uint32_t room, uint8_t *first, uint32_t *flags)
{
    NetSlot *slot = put(0, NET_OP_RECEIVE, number);

    slot->data_offset = NET_BLOCK_SIZE;
    slot->data_length = room;
    region.data[NET_BLOCK_SIZE] = 0;
    server_serve();
    slot->state = NET_SLOT_FREE;
    *first = region.data[NET_BLOCK_SIZE];
    *flags = slot->results[1];

    return slot->error == 0 ? slot->results[0] : 0;
}

/* A program's own card: the ends of the switch in own_card.c, asked for as sockets are. */
static void test_own_cards(void)
{
    static const OwnCardClient client = {frame_out, frame_in, server_changed, take_all};
    static const uint8_t own[6] = {0x52, 0x54, 0, 0x12, 0x34, 0x56};
    static const uint8_t other[6] = {0x52, 0x54, 0, 1, 2, 3};
    static const uint8_t everybody[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
    static const uint8_t group[6] = {0x01, 0x00, 0x5E, 0, 0, 1};
    uint8_t came[64] = {0};
    uint8_t first;
    uint8_t mine[6];
    uint32_t flags;
    NetSlot *slot;

    begin();
    own_cards_start(own, &client);
    takes_all = false;
    has_card = false;
    host_expect_u32("without a card there is none", open_frames(40), 0);
    has_card = true;
    memcpy(came, other, sizeof(other));
    host_expect("with none open the stack has what the card takes", own_cards_from_card(came, 60));

    uint32_t one = open_frames(41);
    uint32_t two = open_frames(42);

    host_expect("two are open, and the card takes all", one != 0 && two != 0 && takes_all);
    slot = ask(NET_OP_NAME, two, 0, 0);
    host_expect("a name is an address of a card's",
                slot->error == 0 && slot->address.family == NET_FAMILY_ETHERNET &&
                    slot->address.length == 6);
    host_expect_u32("made by nobody who sells cards", slot->address.bytes[0] & 3U, 2);
    host_expect("and no other's", memcmp(slot->address.bytes, own, 6) != 0);
    slot = ask(NET_OP_NAME, one, 0, 0);
    memcpy(mine, slot->address.bytes, 6);
    slot = ask(NET_OP_NAME, two, 0, 0);
    host_expect("nor the first one's", memcmp(slot->address.bytes, mine, 6) != 0);
    (void) ask(NET_OP_CLOSE, two, 0, 0);
    two = open_frames(42);
    host_expect("one that is over leaves its address to the next",
                memcmp(ask(NET_OP_NAME, two, 0, 0)->address.bytes, slot->address.bytes, 6) == 0);

    host_expect_u32("nothing has come", receive_frame(one, 100, &first, &flags), 0);
    memcpy(came, mine, 6);
    host_expect("a frame for the first is not the stack's", !own_cards_from_card(came, 60));
    host_expect_u32("the first has it", receive_frame(one, 100, &first, &flags), 60);
    host_expect_u32("from its first byte", first, mine[0]);
    host_expect_u32("once", receive_frame(one, 100, &first, &flags), 0);
    host_expect_u32("and the other none", receive_frame(two, 100, &first, &flags), 0);
    memcpy(came, own, 6);
    host_expect("the machine's own is the stack's", own_cards_from_card(came, 60));
    host_expect_u32("alone", receive_frame(one, 100, &first, &flags), 0);
    memcpy(came, other, 6);
    host_expect("somebody else's is nobody's here", !own_cards_from_card(came, 60));
    host_expect_u32("at all", receive_frame(one, 100, &first, &flags), 0);
    memcpy(came, everybody, 6);
    host_expect("everybody's is the stack's too", own_cards_from_card(came, 60));
    host_expect("and both have it", receive_frame(one, 100, &first, &flags) == 60 &&
                                        receive_frame(two, 100, &first, &flags) == 60);

    host_expect_u32("one to another machine", send_frame(one, other, 80), 0);
    host_expect("goes out alone", frames_out == 80 && frames_in == 0);
    host_expect_u32("one to this machine", send_frame(one, own, 81), 0);
    host_expect("stays in", frames_out == 0 && frames_in == 81);
    host_expect_u32("one to the other program", send_frame(two, mine, 82), 0);
    host_expect("goes there alone", frames_out == 0 && frames_in == 0);
    host_expect_u32("less than all of it is told", receive_frame(one, 40, &first, &flags), 40);
    host_expect_u32("as cut off", flags, NET_FLAG_TRUNCATED);
    host_expect_u32("one to a group", send_frame(one, group, 83), 0);
    host_expect("goes everywhere", frames_out == 83 && frames_in == 83);
    host_expect_u32("the other program too", receive_frame(two, 100, &first, &flags), 83);
    host_expect_u32("but not back", receive_frame(one, 100, &first, &flags), 0);
    host_expect_u32("too short", send_frame(one, other, 13), NET_ERROR_MESSAGE_SIZE);
    host_expect_u32("too long", send_frame(one, other, 1515), NET_ERROR_MESSAGE_SIZE);
    host_expect_u32("the longest", send_frame(one, other, 1514), 0);
    host_expect_u32("another thing than frames", ask(NET_OP_LISTEN, one, 1, 0)->error,
                    NET_ERROR_NOT_SUPPORTED);

    memcpy(came, mine, 6);
    own_cards_from_stack(came, 60);
    host_expect_u32("what the stack sends it", receive_frame(one, 100, &first, &flags), 60);
    for (uint32_t i = 0; i < 40U; i++) {
        (void) own_cards_from_card(came, 60);
    }
    for (uint32_t i = 0; i < 32U; i++) {
        host_expect_u32("as many as a card keeps", receive_frame(one, 100, &first, &flags), 60);
    }
    host_expect_u32("and no more", receive_frame(one, 100, &first, &flags), 0);

    (void) own_cards_from_card(came, 60);
    (void) ask(NET_OP_CLOSE, one, 0, 0);
    host_expect("one is left, and the card takes all", takes_all);
    one = open_frames(41);
    host_expect("the first address is free again, though a later one is taken",
                memcmp(ask(NET_OP_NAME, one, 0, 0)->address.bytes, mine, 6) == 0);
    (void) ask(NET_OP_CLOSE, one, 0, 0);
    (void) ask(NET_OP_CLOSE, two, 0, 0);
    host_expect("the last closed", !takes_all);
    host_expect_u32("nothing is left of any", pieces_out, 1);
    no_memory = true;
    host_expect_u32("no memory", open_frames(43), 0);
    no_memory = false;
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
    test_settled();
    test_events();
    test_list();
    test_full_ring();
    test_network();
    test_names();
    test_names_refused();
    test_echo();
    test_own_cards();
    test_stamps();
}
