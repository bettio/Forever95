/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network stack by itself (ADR-697): a component that is both ends of
 * every conversation, over the address each machine has for itself. It holds
 * the stack's door (components/tcpip/stack.h) to what it promises, and with
 * it the layer under NetBSD's kernel, whose threads, clock, locks and memory
 * are all in use here.
 */

#include <stddef.h>
#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "host_loop.h"
#include "microkit.h"
#include "netbsd/fibers.h"
#include "netbsd/host.h"
#include "netbsd/net_heap.h"
#include "stack.h"

#define KEEPER 0U

#define NS_PER_MS 1000000ULL
/* Nothing here takes this long, on the slowest machine. */
#define PATIENCE_NS (5000ULL * NS_PER_MS)

/* Less than the stack ever waits on its own, to look at its memory. */
#define AT_ONCE_NS (20ULL * NS_PER_MS)

/* BSD's EALREADY and Winsock's WSAEALREADY, which the terms have no name for. */
#define ALREADY_UNDER_WAY (NET_ERROR_BASE + 37U)

#define BACKLOG 5U
#define STREAM_SIZE 300000U
#define PIECE_SIZE 5000U
#define DATAGRAM_MAX 65507U
/* More than the loopback's largest packet, so in two fragments. */
#define DATAGRAM_LARGE 40000U
#define DATAGRAM_BUFFER 200000
/* A stream's, with less room than the largest piece takes. */
#define SMALL_BUFFER 20000
#define ROUNDS 300U
/* More than any machine here has memory for. */
#define FILLED_MAX 400U
/* More than the stack has pools. */
#define REFUSALS 200U
/* The part of its memory that the stack keeps for frames (netbsd/stack.c). */
#define KEPT_PART 16U

/* Behind the door, for the errors that NetBSD's kernel seldom has: BSD's number into the terms'. */
uint32_t stack_error_of(int error);

static void say(const char *what, bool right)
{
    microkit_dbg_puts(what);
    microkit_dbg_puts(right ? ": right\n" : ": wrong\n");
}

/* The owners whose changes are counted, and how many there were. */
static uint32_t watched;
static uint32_t gone;

static void changed(void *owner)
{
    if (owner == &watched) {
        watched++;
    } else if (owner == &gone) {
        gone++;
    }
    stack_wake();
}

static NetAddress self(uint16_t port)
{
    return (NetAddress) {
        .family = NET_FAMILY_IPV4, .length = 4, .port = port, .bytes = {127, 0, 0, 1}};
}

static bool same_address(const NetAddress *one, const NetAddress *other)
{
    return memcmp(one, other, sizeof(*one)) == 0;
}

/* The states of those asked for that the socket comes to have, or 0 when it never does. */
static uint32_t wait_for(StackSocket *socket, uint32_t states)
{
    uint64_t until = host_time() + PATIENCE_NS;
    StackState now;

    for (;;) {
        stack_state(socket, &now);
        if ((now.state & states) != 0 || host_time() >= until) {
            return now.state & states;
        }
        stack_wait(until);
    }
}

/* The watched one is told something before long. */
static bool is_told(void)
{
    uint64_t until = host_time() + PATIENCE_NS;

    while (watched == 0 && host_time() < until) {
        stack_wait(until);
    }

    return watched != 0;
}

static StackSocket *open_socket(uint32_t kind)
{
    StackSocket *socket = NULL;

    return stack_open(NET_FAMILY_IPV4, kind, 0, NULL, &socket) == 0 ? socket : NULL;
}

/* A socket at a port that the stack chooses, listening when it is a stream's. */
static StackSocket *open_bound(uint32_t kind, NetAddress *address)
{
    StackSocket *socket = open_socket(kind);
    NetAddress any = self(0);

    if (socket == NULL || stack_bind(socket, &any) != 0 ||
        stack_name(socket, false, address) != 0 ||
        (kind == NET_KIND_STREAM && stack_listen(socket, BACKLOG) != 0)) {
        return NULL;
    }

    return socket;
}

typedef struct
{
    StackSocket *client;
    StackSocket *server;
} Connection;

/* The watched one is the client of the connection made. */
static bool connect_watched(StackSocket *listening, const NetAddress *address, Connection *made,
                            void *owner)
{
    NetAddress peer;
    NetAddress name;
    uint32_t error;

    made->client = NULL;
    made->server = NULL;
    stack_open(NET_FAMILY_IPV4, NET_KIND_STREAM, 0, owner, &made->client);
    if (made->client == NULL) {
        return false;
    }
    error = stack_connect(made->client, address);

    return (error == 0 || error == NET_ERROR_IN_PROGRESS) &&
           wait_for(made->client, NET_STATE_CONNECTED | NET_STATE_FAILED) == NET_STATE_CONNECTED &&
           wait_for(listening, NET_STATE_READABLE) != 0 &&
           stack_accept(listening, NULL, &made->server, &peer) == 0 &&
           stack_name(made->client, false, &name) == 0 && same_address(&name, &peer) &&
           stack_name(made->client, true, &name) == 0 && same_address(&name, address);
}

static bool connect_to(StackSocket *listening, const NetAddress *address, Connection *made)
{
    return connect_watched(listening, address, made, NULL);
}

/* The byte a stream has at a place, none of which is as those a buffer's length away. */
static uint8_t byte_at(uint32_t place, uint32_t seed)
{
    return (uint8_t) (place * 7U + place / 251U + seed);
}

/* One direction of a conversation. */
typedef struct
{
    StackSocket *from;
    StackSocket *to;
    uint32_t seed;
    uint32_t sent;
    uint32_t received;
    /* The sender had to wait for the receiver. */
    bool held_up;
    bool right;
} Direction;

static uint8_t piece[DATAGRAM_MAX + 1U];

static bool send_piece(Direction *direction)
{
    uint32_t length = STREAM_SIZE - direction->sent;
    uint32_t taken;

    if (length == 0) {
        return false;
    }
    if (length > PIECE_SIZE) {
        length = PIECE_SIZE;
    }
    for (uint32_t i = 0; i < length; i++) {
        piece[i] = byte_at(direction->sent + i, direction->seed);
    }

    uint32_t error = stack_send(direction->from, piece, length, 0, NULL, &taken);

    if (error == NET_ERROR_WOULD_BLOCK) {
        direction->held_up = true;
    } else if (error != 0) {
        direction->right = false;
    }
    direction->sent += taken;

    return taken != 0;
}

static bool receive_piece(Direction *direction)
{
    NetAddress nobody;
    uint32_t flags = 0;
    uint32_t length;
    uint32_t error = stack_receive(direction->to, piece, PIECE_SIZE, &flags, &nobody, &length);

    if (error != 0) {
        direction->right = direction->right && error == NET_ERROR_WOULD_BLOCK;
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if (piece[i] != byte_at(direction->received + i, direction->seed)) {
            direction->right = false;
        }
    }
    direction->received += length;

    return length != 0;
}

/* Two streams at once, one each way, whose receivers begin only when the senders can go no further.
 */
static void talk(const Connection *connection)
{
    Direction there = {
        .from = connection->client, .to = connection->server, .seed = 1, .right = true};
    Direction back = {
        .from = connection->server, .to = connection->client, .seed = 100, .right = true};
    uint64_t until = host_time() + PATIENCE_NS * 2U;

    while (there.received + back.received < 2U * STREAM_SIZE && host_time() < until) {
        bool moved = send_piece(&there);

        moved = send_piece(&back) || moved;
        if (there.held_up && back.held_up) {
            moved = receive_piece(&there) || moved;
            moved = receive_piece(&back) || moved;
        }
        if (!moved) {
            stack_wait(until);
        }
    }
    say("both ways at once",
        there.right && back.right && there.received == STREAM_SIZE && back.received == STREAM_SIZE);
}

static bool receive_exactly(StackSocket *socket, uint32_t flags, const char *expected)
{
    uint8_t got[16];
    uint32_t length = 0;
    NetAddress nobody;

    return wait_for(socket,
                    (flags & NET_FLAG_URGENT) != 0 ? NET_STATE_URGENT : NET_STATE_READABLE) != 0 &&
           stack_receive(socket, got, sizeof(got), &flags, &nobody, &length) == 0 &&
           length == strlen(expected) && memcmp(got, expected, length) == 0;
}

static bool send_text(StackSocket *socket, uint32_t flags, const char *text)
{
    uint32_t sent;

    return stack_send(socket, text, strlen(text), flags, NULL, &sent) == 0 && sent == strlen(text);
}

/* What a text that is not sent is refused with. */
static uint32_t refusal_of(StackSocket *socket, const char *text)
{
    uint32_t sent;

    return stack_send(socket, text, strlen(text), 0, NULL, &sent);
}

static bool at_end(StackSocket *socket)
{
    uint8_t got[1];
    uint32_t flags = 0;
    uint32_t length = 1;
    NetAddress nobody;

    return wait_for(socket, NET_STATE_ENDED) != 0 &&
           stack_receive(socket, got, sizeof(got), &flags, &nobody, &length) == 0 && length == 0;
}

/* Its owner hears of what comes, how much it is, and of room to send again. */
static void hold_what_is_told(StackSocket *listening, const NetAddress *address)
{
    Connection connection;
    StackState now;

    if (!connect_watched(listening, address, &connection, &watched)) {
        say("told of what comes", false);
        return;
    }
    watched = 0;

    bool told = send_text(connection.server, 0, "seven b") && is_told();

    stack_state(connection.client, &now);
    say("told of what comes",
        told && now.waiting == 7U && receive_exactly(connection.client, 0, "seven b"));

    Direction there = {
        .from = connection.client, .to = connection.server, .seed = 3, .right = true};

    while (send_piece(&there)) {
    }
    watched = 0;
    while (there.received < there.sent && receive_piece(&there)) {
    }
    say("told of room",
        there.held_up && is_told() && wait_for(connection.client, NET_STATE_WRITABLE) != 0);
    stack_close(connection.client, false);
    stack_close(connection.server, false);
}

/* What it is told that asks for one byte more. */
static uint32_t receiving(StackSocket *socket)
{
    uint8_t got[1];
    uint32_t flags = 0;
    uint32_t length;
    NetAddress nobody;

    return stack_receive(socket, got, sizeof(got), &flags, &nobody, &length);
}

static uint32_t states_of(StackSocket *socket)
{
    StackState now;

    stack_state(socket, &now);

    return now.state;
}

static bool has_error(StackSocket *socket, uint32_t error)
{
    int32_t values[2];

    return stack_get_option(socket, NetOptionError, values) == 0 && values[0] == (int32_t) error;
}

/* The other side of a connection that was cut hears so as often as it asks. */
static bool knows_of_the_cut(StackSocket *socket)
{
    return wait_for(socket, NET_STATE_FAILED) != 0 && has_error(socket, NET_ERROR_RESET) &&
           has_error(socket, NET_ERROR_RESET) && receiving(socket) == NET_ERROR_RESET &&
           receiving(socket) == NET_ERROR_RESET && refusal_of(socket, "late") == NET_ERROR_RESET &&
           refusal_of(socket, "later") == NET_ERROR_RESET &&
           (states_of(socket) & (NET_STATE_FAILED | NET_STATE_ENDED | NET_STATE_READABLE)) ==
               (NET_STATE_FAILED | NET_STATE_ENDED | NET_STATE_READABLE);
}

/* With something nobody received a stream is cut when it is closed. */
static void hold_what_is_unread(StackSocket *listening, const NetAddress *address)
{
    Connection connection;
    bool right = connect_to(listening, address, &connection) &&
                 send_text(connection.server, 0, "never read") &&
                 wait_for(connection.client, NET_STATE_READABLE) != 0;

    stack_close(connection.client, false);
    say("closed with something unread", right && knows_of_the_cut(connection.server));
    stack_close(connection.server, false);
}

/* A connection under way is not begun again, and is made all the same. */
static bool is_under_way(StackSocket *socket, const NetAddress *address)
{
    StackState now;
    bool right = stack_connect(socket, address) == NET_ERROR_IN_PROGRESS;

    stack_state(socket, &now);
    right =
        right && (now.state & (NET_STATE_CONNECTING | NET_STATE_CONNECTED)) == NET_STATE_CONNECTING;

    return right && stack_connect(socket, address) == ALREADY_UNDER_WAY &&
           wait_for(socket, NET_STATE_CONNECTED | NET_STATE_FAILED) == NET_STATE_CONNECTED;
}

static void hold_a_stream(void)
{
    static const int32_t at_once[2] = {1, 0};
    NetAddress address;
    NetAddress peer;
    StackSocket *listening = open_bound(NET_KIND_STREAM, &address);
    StackSocket *none = NULL;
    Connection connection;
    int32_t error[2];

    say("nobody to accept",
        listening != NULL && address.port != 0 &&
            stack_accept(listening, NULL, &none, &peer) == NET_ERROR_WOULD_BLOCK);
    if (!connect_to(listening, &address, &connection)) {
        say("a connection", false);
        return;
    }
    say("a connection", true);
    talk(&connection);

    say("an urgent byte beside the others",
        send_text(connection.client, 0, "slow") &&
            send_text(connection.client, NET_FLAG_URGENT, "!") &&
            receive_exactly(connection.server, NET_FLAG_URGENT, "!") &&
            receive_exactly(connection.server, 0, "slow"));

    say("one end closed and the other open",
        stack_shutdown(connection.client, NET_SHUTDOWN_SEND) == 0 && at_end(connection.server) &&
            refusal_of(connection.client, "late") == NET_ERROR_SHUT_DOWN &&
            send_text(connection.server, 0, "last") &&
            receive_exactly(connection.client, 0, "last"));
    stack_close(connection.server, false);
    say("both ends closed", at_end(connection.client));
    stack_close(connection.client, false);
    hold_what_is_told(listening, &address);

    bool again = connect_to(listening, &address, &connection) &&
                 stack_set_option(connection.client, NetOptionLinger, at_once) == 0;

    stack_close(connection.client, false);
    say("a connection cut", again && knows_of_the_cut(connection.server));
    stack_close(connection.server, false);
    again = connect_to(listening, &address, &connection) &&
            send_text(connection.client, 0, "there still") &&
            wait_for(connection.server, NET_STATE_READABLE) != 0;
    stack_close(connection.client, true);
    say("a connection closed by cutting it",
        again && wait_for(connection.server, NET_STATE_FAILED) != 0 &&
            receive_exactly(connection.server, 0, "there still") &&
            knows_of_the_cut(connection.server));
    stack_close(connection.server, false);

    hold_what_is_unread(listening, &address);

    /* Connections nobody has accepted go with the socket they wait at. */
    connection.client = open_socket(NET_KIND_STREAM);
    again = is_under_way(connection.client, &address);
    say("a connection under way", again);
    stack_close(listening, false);
    say("a listener gone", again && wait_for(connection.client, NET_STATE_FAILED) != 0);
    stack_close(connection.client, false);

    connection.client = open_socket(NET_KIND_STREAM);
    stack_connect(connection.client, &address);
    say("a connection refused",
        wait_for(connection.client, NET_STATE_FAILED) != 0 &&
            stack_get_option(connection.client, NetOptionError, error) == 0 &&
            error[0] == (int32_t) NET_ERROR_REFUSED);
    stack_close(connection.client, false);
}

/*
 * What has any room is taken whole, however much it is, and then nothing more
 * until there is room again. All of it comes, and the buffer is as before.
 */
static void hold_what_is_taken(void)
{
    static const int32_t small[2] = {SMALL_BUFFER, 0};
    int32_t values[2];
    NetAddress address;
    StackSocket *listening = open_bound(NET_KIND_STREAM, &address);
    Connection connection;
    uint32_t sent = 0;

    if (!connect_to(listening, &address, &connection)) {
        say("all or nothing", false);
        return;
    }

    Direction there = {.from = connection.client,
                       .to = connection.server,
                       .seed = 5,
                       .sent = DATAGRAM_MAX,
                       .right = true};
    uint64_t until = host_time() + PATIENCE_NS;

    for (uint32_t i = 0; i < DATAGRAM_MAX; i++) {
        piece[i] = byte_at(i, there.seed);
    }

    bool taken = stack_set_option(connection.client, NetOptionSendBuffer, small) == 0 &&
                 stack_send(connection.client, piece, DATAGRAM_MAX, 0, NULL, &sent) == 0 &&
                 sent == DATAGRAM_MAX &&
                 stack_get_option(connection.client, NetOptionSendBuffer, values) == 0 &&
                 values[0] == SMALL_BUFFER &&
                 (states_of(connection.client) & NET_STATE_WRITABLE) == 0 &&
                 refusal_of(connection.client, "!") == NET_ERROR_WOULD_BLOCK;

    while (there.received < DATAGRAM_MAX && host_time() < until) {
        if (!receive_piece(&there)) {
            stack_wait(until);
        }
    }
    say("all or nothing", taken && there.right && there.received == DATAGRAM_MAX &&
                              wait_for(connection.client, NET_STATE_WRITABLE) != 0 &&
                              send_text(connection.client, 0, "!") &&
                              receive_exactly(connection.server, 0, "!"));
    stack_close(connection.client, false);
    stack_close(connection.server, false);
    stack_close(listening, false);
}

/* An address nobody has a socket at any more. */
static NetAddress deserted(uint32_t kind)
{
    NetAddress address;
    StackSocket *socket = open_bound(kind, &address);

    stack_close(socket, false);

    return address;
}

static bool has_option(StackSocket *socket, net_option_t option)
{
    int32_t values[2];

    return stack_get_option(socket, option, values) == 0 && values[0] == 1;
}

/* A call that nobody took is made to somebody else by the same socket, from the same address. */
static void hold_another_try(void)
{
    static const int32_t yes[2] = {1, 0};
    static const int32_t room[2] = {SMALL_BUFFER, 0};
    NetAddress address;
    NetAddress nowhere = deserted(NET_KIND_STREAM);
    NetAddress own = self(0);
    NetAddress peer;
    StackSocket *listening = open_bound(NET_KIND_STREAM, &address);
    StackSocket *caller = open_socket(NET_KIND_STREAM);
    StackSocket *called = NULL;
    int32_t values[2];
    bool right = states_of(caller) == 0 && stack_bind(caller, &own) == 0 &&
                 states_of(caller) == NET_STATE_BOUND && stack_name(caller, false, &own) == 0 &&
                 stack_set_option(caller, NetOptionNoDelay, yes) == 0 &&
                 stack_set_option(caller, NetOptionKeepAlive, yes) == 0 &&
                 stack_set_option(caller, NetOptionSendBuffer, room) == 0;

    for (uint32_t i = 0; i < 2U; i++) {
        right = right && stack_connect(caller, &nowhere) == NET_ERROR_IN_PROGRESS &&
                wait_for(caller, NET_STATE_FAILED) != 0 &&
                (states_of(caller) & (NET_STATE_ENDED | NET_STATE_CONNECTED)) == 0 &&
                stack_get_option(caller, NetOptionError, values) == 0 &&
                values[0] == (int32_t) NET_ERROR_REFUSED;
    }
    right = right && stack_connect(caller, &address) == NET_ERROR_IN_PROGRESS &&
            wait_for(caller, NET_STATE_CONNECTED | NET_STATE_FAILED) == NET_STATE_CONNECTED &&
            wait_for(listening, NET_STATE_READABLE) != 0 &&
            stack_accept(listening, NULL, &called, &peer) == 0;
    say("another try", right && send_text(caller, 0, "at last") &&
                           receive_exactly(called, 0, "at last") &&
                           send_text(called, 0, "indeed") && receive_exactly(caller, 0, "indeed"));
    say("by the same address and options",
        right && same_address(&peer, &own) && has_option(caller, NetOptionNoDelay) &&
            has_option(caller, NetOptionKeepAlive) &&
            stack_get_option(caller, NetOptionSendBuffer, values) == 0 && values[0] == room[0]);
    stack_close(caller, false);
    if (called != NULL) {
        stack_close(called, false);
    }
    stack_close(listening, false);
}

/* Whose a port is. */
static void hold_whose_a_port_is(void)
{
    static const int32_t yes[2] = {1, 0};
    NetAddress address;
    NetAddress everywhere;
    StackSocket *one = open_bound(NET_KIND_STREAM, &address);
    StackSocket *other = open_socket(NET_KIND_STREAM);
    StackSocket *third = open_socket(NET_KIND_STREAM);
    Connection connection;

    everywhere = address;
    memset(everywhere.bytes, 0, sizeof(everywhere.bytes));
    say("a port at one address and at all of them", stack_bind(other, &everywhere) == 0);
    say("but not twice at the same", stack_bind(third, &address) == NET_ERROR_IN_USE &&
                                         stack_bind(third, &everywhere) == NET_ERROR_IN_USE);
    say("unless the second one shares it",
        stack_set_option(third, NetOptionReuseAddress, yes) == 0 &&
            stack_bind(third, &everywhere) == 0 && stack_bind(third, &address) != 0);
    stack_close(third, false);
    third = open_socket(NET_KIND_STREAM);
    say("which the first one does not say",
        stack_set_option(one, NetOptionReuseAddress, yes) == 0 &&
            stack_bind(third, &address) == NET_ERROR_IN_USE);
    stack_close(third, false);
    stack_close(other, false);

    /* The side that closes first remembers the connection for a minute. */
    bool made = connect_to(one, &address, &connection);

    stack_close(connection.server, false);
    made = made && at_end(connection.client);
    stack_close(connection.client, false);
    stack_close(one, false);
    stack_wait(host_time() + AT_ONCE_NS);
    one = open_socket(NET_KIND_STREAM);
    say("a port again once its connections are over",
        made && stack_bind(one, &address) == 0 && stack_listen(one, BACKLOG) == 0 &&
            (states_of(one) & NET_STATE_LISTENING) != 0 && connect_to(one, &address, &connection));
    stack_close(connection.client, false);
    stack_close(connection.server, false);
    stack_close(one, false);
}

/* One datagram there, whole, and from whom. */
static bool pass(StackSocket *from, const NetAddress *sender, StackSocket *to,
                 const NetAddress *address, uint32_t size)
{
    NetAddress who;
    uint32_t flags = 0;
    uint32_t length;

    for (uint32_t i = 0; i < size; i++) {
        piece[i] = byte_at(i, size);
    }
    if (stack_send(from, piece, size, 0, address, &length) != 0 || length != size) {
        return false;
    }
    memset(piece, 0, sizeof(piece));
    if (wait_for(to, NET_STATE_READABLE) == 0 ||
        stack_receive(to, piece, sizeof(piece), &flags, &who, &length) != 0 || length != size ||
        flags != 0 || !same_address(&who, sender)) {
        return false;
    }
    for (uint32_t i = 0; i < size; i++) {
        if (piece[i] != byte_at(i, size)) {
            return false;
        }
    }

    return true;
}

static bool has_waiting(StackSocket *socket, uint32_t bytes)
{
    StackState now;

    if (bytes != 0 && wait_for(socket, NET_STATE_READABLE) == 0) {
        return false;
    }
    stack_state(socket, &now);

    return now.waiting == bytes;
}

/* Nobody takes them, and nothing is heard of that; then the socket belongs to nobody again. */
static void hold_lost_datagrams(void)
{
    NetAddress nowhere = deserted(NET_KIND_DATAGRAM);
    NetAddress nobody;
    StackSocket *socket = open_socket(NET_KIND_DATAGRAM);
    bool right = stack_connect(socket, &nowhere) == 0;

    for (uint32_t i = 0; i < 3U; i++) {
        right = right && send_text(socket, 0, "?");
        stack_wait(host_time() + AT_ONCE_NS);
        right = right && receiving(socket) == NET_ERROR_WOULD_BLOCK &&
                (states_of(socket) & (NET_STATE_FAILED | NET_STATE_READABLE)) == 0;
    }
    say("datagrams nobody takes", right);
    memset(&nobody, 0, sizeof(nobody));
    say("a peer let go", stack_connect(socket, &nobody) == 0 &&
                             stack_connect(socket, &nobody) == 0 &&
                             stack_name(socket, true, &nobody) == NET_ERROR_NOT_CONNECTED);
    stack_close(socket, false);
}

static void hold_datagrams(void)
{
    static const int32_t large[2] = {DATAGRAM_BUFFER, 0};
    static const int32_t small[2] = {SMALL_BUFFER, 0};
    NetAddress here;
    NetAddress there;
    NetAddress who;
    StackSocket *one = open_bound(NET_KIND_DATAGRAM, &here);
    StackSocket *other = open_bound(NET_KIND_DATAGRAM, &there);
    StackSocket *third = open_socket(NET_KIND_DATAGRAM);
    uint8_t few[4];
    uint32_t flags = 0;
    uint32_t length;

    if (one == NULL || other == NULL) {
        say("a datagram", false);
        return;
    }
    say("a datagram",
        pass(one, &here, other, &there, 1U) && pass(other, &there, one, &here, 1472U));
    say("a datagram of nothing", pass(one, &here, other, &there, 0));
    say("a datagram past the buffer",
        stack_set_option(third, NetOptionSendBuffer, small) == 0 &&
            stack_send(third, piece, DATAGRAM_LARGE, 0, &there, &length) == NET_ERROR_MESSAGE_SIZE);
    stack_close(third, false);
    say("a datagram in fragments", stack_set_option(other, NetOptionReceiveBuffer, large) == 0 &&
                                       pass(one, &here, other, &there, DATAGRAM_LARGE));
    say("the largest datagram", pass(one, &here, other, &there, DATAGRAM_MAX) &&
                                    stack_send(one, piece, DATAGRAM_MAX + 1U, 0, &there, &length) ==
                                        NET_ERROR_MESSAGE_SIZE);

    bool cut = stack_connect(one, &there) == 0 && send_text(one, 0, "too long") &&
               send_text(one, 0, "next") && wait_for(other, NET_STATE_READABLE) != 0 &&
               stack_receive(other, few, sizeof(few), &flags, &who, &length) == 0;

    say("a datagram cut to fit", cut && length == sizeof(few) && flags == NET_FLAG_TRUNCATED &&
                                     memcmp(few, "too ", sizeof(few)) == 0);
    say("how much the next one has",
        send_text(one, 0, "the first") && send_text(one, 0, "and more") && has_waiting(other, 4U) &&
            receive_exactly(other, 0, "next") && has_waiting(other, 9U) &&
            receive_exactly(other, 0, "the first") && receive_exactly(other, 0, "and more") &&
            has_waiting(other, 0) && send_text(one, 0, "next"));
    say("a look before taking",
        receive_exactly(other, NET_FLAG_PEEK, "next") && receive_exactly(other, 0, "next"));
    say("a port in use", stack_bind(open_socket(NET_KIND_DATAGRAM), &there) == NET_ERROR_IN_USE);
    say("what came before its peer was named",
        send_text(one, 0, "anybody's") && has_waiting(other, 9U) &&
            stack_connect(other, &here) == 0 && has_waiting(other, 0) &&
            send_text(one, 0, "its own") && receive_exactly(other, 0, "its own"));
    stack_close(one, false);
    stack_close(other, false);
}

/* 20 segments (netbsd/include/opt_forever95.h). */
#define FIRST_WINDOW 29200

typedef struct
{
    net_option_t option;
    uint32_t kind;
    int32_t values[2];
} OptionCase;

static void hold_options(void)
{
    static const OptionCase cases[] = {
        {NetOptionReuseAddress, NET_KIND_STREAM, {1, 0}},
        {NetOptionKeepAlive, NET_KIND_STREAM, {1, 0}},
        {NetOptionBroadcast, NET_KIND_DATAGRAM, {1, 0}},
        {NetOptionUrgentInline, NET_KIND_STREAM, {1, 0}},
        {NetOptionNoRoute, NET_KIND_DATAGRAM, {1, 0}},
        {NetOptionNoDelay, NET_KIND_STREAM, {1, 0}},
        {NetOptionSendBuffer, NET_KIND_STREAM, {20000, 0}},
        {NetOptionReceiveBuffer, NET_KIND_DATAGRAM, {30000, 0}},
        {NetOptionTimeToLive, NET_KIND_DATAGRAM, {7, 0}},
        {NetOptionLinger, NET_KIND_STREAM, {1, 5}},
    };
    int32_t values[2];
    bool right = true;

    for (uint32_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        const OptionCase *one = &cases[i];
        StackSocket *socket = open_socket(one->kind);
        bool new_here = stack_get_option(socket, one->option, values) == 0 &&
                        memcmp(values, one->values, sizeof(values)) != 0;

        if (!new_here || stack_set_option(socket, one->option, one->values) != 0 ||
            stack_get_option(socket, one->option, values) != 0 ||
            memcmp(values, one->values, sizeof(values)) != 0 ||
            stack_get_option(socket, NetOptionKind, values) != 0 ||
            values[0] != (int32_t) one->kind) {
            right = false;
        }
        stack_close(socket, false);
    }
    say("options", right);

    StackSocket *socket = open_socket(NET_KIND_STREAM);

    say("a first window that a card has room for",
        stack_get_option(socket, NetOptionReceiveBuffer, values) == 0 && values[0] == FIRST_WINDOW);

    say("options there are not",
        stack_set_option(socket, NetOptionKind, cases[0].values) == NET_ERROR_NO_OPTION &&
            stack_set_option(socket, NetOptionError, cases[0].values) == NET_ERROR_NO_OPTION &&
            stack_set_option(socket, NetOptionListening, cases[0].values) == NET_ERROR_NO_OPTION &&
            stack_get_option(socket, (net_option_t) (NetOptionGroupLeave + 1), values) ==
                NET_ERROR_NO_OPTION);
    stack_close(socket, false);
}

static void hold_refusals(void)
{
    StackSocket *socket = NULL;
    NetAddress address = self(0);

    say("another family",
        stack_open(NET_FAMILY_IPV6, NET_KIND_STREAM, 0, NULL, &socket) == NET_ERROR_FAMILY);
    say("errors by the terms' numbers",
        stack_error_of(0) == 0 && stack_error_of(1) == NET_ERROR_ACCESS &&
            stack_error_of(12) == NET_ERROR_NO_BUFFERS &&
            stack_error_of(32) == NET_ERROR_SHUT_DOWN && stack_error_of(61) == NET_ERROR_REFUSED);
    say("another kind", stack_open(NET_FAMILY_IPV4, 9U, 0, NULL, &socket) == NET_ERROR_BASE + 44U);

    socket = open_socket(NET_KIND_STREAM);
    say("nobody listens there", stack_accept(socket, NULL, &socket, &address) == NET_ERROR_INVALID);
    address = self(0);
    address.length = 3;

    bool refused = stack_bind(socket, &address) == NET_ERROR_INVALID;

    address = self(0);
    address.bytes[0] = 10;
    say("an address of another machine",
        refused && stack_bind(socket, &address) == NET_ERROR_NOT_AVAILABLE);
    say("no connection", !send_text(socket, 0, "to nobody") &&
                             stack_name(socket, true, &address) == NET_ERROR_NOT_CONNECTED);
    stack_close(socket, false);
}

/* Ports the stack chooses are not one after the other, as they would be for whoever guesses them.
 */
static void hold_the_ports(void)
{
    StackSocket *sockets[8];
    NetAddress address;
    uint32_t last = 0;
    uint32_t apart = 0;

    for (uint32_t i = 0; i < 8U; i++) {
        sockets[i] = open_bound(NET_KIND_DATAGRAM, &address);
        apart += address.port + 1U != last && last + 1U != address.port;
        last = address.port;
    }
    for (uint32_t i = 0; i < 8U; i++) {
        stack_close(sockets[i], false);
    }
    say("ports nobody can guess", apart > 4U);
}

static void hold_the_clock(void)
{
    uint64_t asked = 100U * NS_PER_MS;
    uint64_t before;
    bool at_once = false;

    /* What was told while nobody waited ends the first wait at once, unless the host is slow. */
    for (uint32_t i = 0; i < 10U && !at_once; i++) {
        before = host_time();
        stack_wake();
        stack_wait(before + PATIENCE_NS);
        at_once = host_time() - before < AT_ONCE_NS;
    }

    before = host_time();
    do {
        stack_wait(before + asked);
    } while (host_time() - before < asked);
    say("a time to wait", at_once && host_time() - before < PATIENCE_NS);
}

/* Connections made and cut over and over take no more memory than the first few. */
static void hold_the_memory(void)
{
    static const int32_t at_once[2] = {1, 0};
    NetAddress address;
    StackSocket *listening = open_bound(NET_KIND_STREAM, &address);
    uint32_t held = 0;
    uint32_t made = 0;

    for (uint32_t i = 0; i < ROUNDS; i++) {
        Connection connection;

        if (i == ROUNDS / 10U) {
            held = net_heap_held();
        }
        if (!connect_to(listening, &address, &connection) ||
            stack_set_option(connection.client, NetOptionLinger, at_once) != 0) {
            break;
        }
        stack_close(connection.client, false);
        wait_for(connection.server, NET_STATE_FAILED);
        stack_close(connection.server, false);
        made++;
    }
    stack_close(listening, false);
    say("connection after connection", made == ROUNDS && net_heap_held() <= held);
    say("no deep stack", fibers_deepest_stack() < FIBER_STACK_SIZE / 2U);
}

typedef struct
{
    Connection connection;
    Direction there;
} Filled;

/* Everything a sender may send with nobody receiving, or nothing for want of memory. */
static bool fill(Filled *filled, StackSocket *listening, const NetAddress *address, uint32_t seed)
{
    if (!connect_to(listening, address, &filled->connection)) {
        return false;
    }
    filled->there = (Direction) {.from = filled->connection.client,
                                 .to = filled->connection.server,
                                 .seed = seed,
                                 .right = true};
    while (send_piece(&filled->there)) {
    }

    return true;
}

/*
 * Connections with all their buffers full until there is no memory for one
 * more: nothing hangs, and something is left for what comes in; one that has
 * sent nothing yet may not until it is told, once, however often it tried, and
 * one closed meanwhile never is; those there are lose nothing, the next one
 * has room at once, and most of what the many took goes back to the machine.
 */
static void hold_the_limit(void)
{
    static Filled filled[FILLED_MAX];
    NetAddress address;
    StackSocket *listening = open_bound(NET_KIND_STREAM, &address);
    uint32_t count = 0;
    uint32_t right = 0;
    Connection idle;
    Connection given_up;
    bool idle_there = connect_watched(listening, &address, &idle, &watched) &&
                      connect_watched(listening, &address, &given_up, &gone);

    while (count < FILLED_MAX && fill(&filled[count], listening, &address, count)) {
        count++;
    }

    uint32_t most = net_heap_held();

    StackState now;

    say("memory runs out", count > 1U && count < FILLED_MAX);
    say("but for what comes in", net_heap_left() >= net_heap_limit() / KEPT_PART);
    idle_there = idle_there && refusal_of(idle.client, "early") == NET_ERROR_WOULD_BLOCK &&
                 refusal_of(given_up.client, "never") == NET_ERROR_WOULD_BLOCK &&
                 refusal_of(idle.client, "again") == NET_ERROR_WOULD_BLOCK;
    /* Each looks for some in all of the stack's pools, and begins one further on. */
    for (uint32_t i = 0; i < REFUSALS && idle_there; i++) {
        idle_there = refusal_of(idle.client, "again") == NET_ERROR_WOULD_BLOCK;
    }
    stack_state(idle.client, &now);
    say("no sending without it", idle_there && (now.state & NET_STATE_WRITABLE) == 0);
    stack_close(given_up.client, false);
    stack_close(given_up.server, false);
    gone = 0;
    watched = 0;
    if (filled[count].connection.client != NULL) {
        stack_close(filled[count].connection.client, false);
    }
    for (uint32_t i = 0; i < count; i++) {
        Direction *there = &filled[i].there;
        uint64_t until = host_time() + PATIENCE_NS;

        while (there->received < there->sent && host_time() < until) {
            if (!receive_piece(there)) {
                stack_wait(until);
            }
        }
        right += there->right && there->received == there->sent;
        stack_close(filled[i].connection.client, false);
        stack_close(filled[i].connection.server, false);
    }
    say("and nothing is lost", right == count);

    StackSocket *at_once = open_socket(NET_KIND_STREAM);

    say("room at once", at_once != NULL);
    if (at_once != NULL) {
        stack_close(at_once, false);
    }
    say("the one that waited is told",
        wait_for(idle.client, NET_STATE_WRITABLE) != 0 && watched == 1U && gone == 0 &&
            send_text(idle.client, 0, "later") && receive_exactly(idle.server, 0, "later"));
    stack_close(idle.client, false);
    stack_close(idle.server, false);

    Connection next;

    if (!connect_to(listening, &address, &next)) {
        say("then there is some again", false);
        return;
    }
    say("then there is some again", true);
    talk(&next);
    stack_close(next.client, false);
    stack_close(next.server, false);
    stack_close(listening, false);

    uint64_t until = host_time() + PATIENCE_NS * 2U;

    while (net_heap_held() > most / 2U && host_time() < until) {
        stack_wait(until);
    }
    say("which the machine has back", net_heap_held() <= most / 2U);
}

/*
 * A card of the test's own, on a network with one other machine, which is
 * played here. It has a place for a frame or, when it is full, none.
 */
#define FRAME_MAX 1514U
#define FRAME_MIN 60U
#define FRAMES_KEPT 8U
#define ETHERNET_HEADER 14U
#define IP_HEADER 20U
#define UDP_HEADER 8U
#define TEXT_AT (ETHERNET_HEADER + IP_HEADER + UDP_HEADER)
/* Longer than the stack could keep a frame that it may send. */
#define A_WHILE_NS (200ULL * NS_PER_MS)
/* Longer than it takes to look at all of its memory, and shorter than it waits for an answer. */
#define LONG_WAIT_NS (1800ULL * NS_PER_MS)

static const uint8_t own_card[6] = {2, 0, 0, 0, 0, 1};
static const uint8_t other_card[6] = {2, 0, 0, 0, 0, 2};
static const NetAddress own_host = {
    .family = NET_FAMILY_IPV4, .length = 4, .bytes = {192, 0, 2, 1}};
static const NetAddress other_host = {
    .family = NET_FAMILY_IPV4, .length = 4, .port = 9, .bytes = {192, 0, 2, 2}};

static bool full;
static uint8_t place[FRAME_MAX];
/* The first bytes of the frames that went out, and how often the other's address was asked for. */
static uint8_t went[FRAMES_KEPT][FRAME_MIN];
static uint32_t went_count;
static uint32_t questions;

static uint8_t *card_place(void *owner)
{
    return owner == &full && !full ? place : NULL;
}

/* Whether the card was to take the frames to groups, and how often it was told. */
static bool groups_wanted;
static uint32_t groups_told;

static void card_groups(void *owner, bool listens)
{
    (void) owner;
    groups_wanted = listens;
    groups_told++;
}

static void card_send(void *owner, uint8_t *in, uint32_t length)
{
    static const uint8_t question[] = {8, 6, 0, 1, 8, 0, 6, 4, 0, 1};

    (void) owner;
    if (memcmp(&in[12], question, sizeof(question)) == 0) {
        /* The stack tells the others of its own address in the same way. */
        questions += memcmp(&in[38], other_host.bytes, 4) == 0;
    } else if (went_count < FRAMES_KEPT) {
        memcpy(went[went_count], in, length < FRAME_MIN ? length : FRAME_MIN);
        went_count++;
    }
}

static bool goes_out(uint32_t frames)
{
    uint64_t until = host_time() + PATIENCE_NS;

    while (went_count < frames && host_time() < until) {
        stack_wait(until);
    }

    return went_count == frames;
}

static bool carries(uint32_t frame, const char *text)
{
    return memcmp(&went[frame][TEXT_AT], text, strlen(text)) == 0;
}

/* The other machine's answer to the question for its hardware address. */
static bool answer_who_has(StackCard *card)
{
    static const uint8_t kinds[] = {8, 6, 0, 1, 8, 0, 6, 4, 0, 2};
    uint8_t answer[FRAME_MIN] = {0};

    memcpy(answer, own_card, 6);
    memcpy(&answer[6], other_card, 6);
    memcpy(&answer[12], kinds, sizeof(kinds));
    memcpy(&answer[22], other_card, 6);
    memcpy(&answer[28], other_host.bytes, 4);
    memcpy(&answer[32], own_card, 6);
    memcpy(&answer[38], own_host.bytes, 4);

    return stack_card_receive(card, answer, sizeof(answer));
}

static void let_pass(uint64_t time)
{
    uint64_t until = host_time() + time;

    while (host_time() < until) {
        stack_wait(until);
    }
}

/* The frame of a datagram, turned round: from the other machine, with another text as long. */
static bool answer_datagram(StackCard *card, uint32_t frame, const char *text)
{
    uint8_t answer[FRAME_MIN];

    memcpy(answer, went[frame], sizeof(answer));
    memcpy(answer, own_card, 6);
    memcpy(&answer[6], other_card, 6);
    /* The two addresses, and the two ports, in each other's place leave the header's sum as it is.
     */
    memcpy(&answer[26], other_host.bytes, 4);
    memcpy(&answer[30], own_host.bytes, 4);
    memcpy(&answer[34], &went[frame][36], 2);
    memcpy(&answer[36], &went[frame][34], 2);
    /* A datagram may come without a sum of its own. */
    answer[40] = 0;
    answer[41] = 0;
    memcpy(&answer[TEXT_AT], text, strlen(text));

    return stack_card_receive(card, answer, sizeof(answer));
}

static void hold_a_card(void)
{
    static const StackCardDriver driver = {card_place, card_send, card_groups};
    const StackAddress address = {own_host, 24, {0}};
    StackCard *card = NULL;
    StackSocket *socket = open_socket(NET_KIND_DATAGRAM);
    uint32_t sent;

    say("a card",
        stack_card_open(own_card, &driver, &full, &card) == 0 &&
            stack_send(socket, "nowhere", 7, 0, &other_host, &sent) == NET_ERROR_UNREACHABLE &&
            stack_card_set_address(card, &address) == 0);

    /* What is to be sent waits for the answer, however long the other takes. */
    bool waits = stack_send(socket, "one", 3, 0, &other_host, &sent) == 0;

    let_pass(LONG_WAIT_NS);
    waits = waits && questions >= 1U && went_count == 0;
    say("the other's hardware address asked for",
        waits && answer_who_has(card) && goes_out(1) && carries(0, "one"));

    /* Three frames for a card that has no place for them. */
    full = true;

    bool taken = stack_send(socket, "two", 3, 0, &other_host, &sent) == 0 &&
                 stack_send(socket, "three", 5, 0, &other_host, &sent) == 0 &&
                 stack_send(socket, "four", 4, 0, &other_host, &sent) == 0;

    let_pass(A_WHILE_NS);
    taken = taken && went_count == 1;
    full = false;
    stack_card_ready(card);
    say("frames that wait for a place",
        taken && goes_out(4) && carries(1, "two") && carries(2, "three") && carries(3, "four"));
    say("a frame that comes", answer_datagram(card, 0, "ONE") && receive_exactly(socket, 0, "ONE"));

    /* 239.129.2.3, by the one interface there is. With an address the machine is in one already. */
    static const int32_t group[2] = {0x030281EF, 0};
    bool heard = groups_told != 0 && !groups_wanted &&
                 stack_set_option(socket, NetOptionGroupJoin, group) == 0 && groups_wanted;

    say("a group's frames wanted while somebody is in it",
        heard && stack_set_option(socket, NetOptionGroupLeave, group) == 0 && !groups_wanted);
    say("no address any more",
        stack_card_set_address(card, NULL) == 0 &&
            stack_send(socket, "late", 4, 0, &other_host, &sent) == NET_ERROR_UNREACHABLE);
    stack_close(socket, false);
}

static void main_of_self(void)
{
    hold_a_stream();
    hold_what_is_taken();
    hold_another_try();
    hold_whose_a_port_is();
    hold_datagrams();
    hold_lost_datagrams();
    hold_options();
    hold_refusals();
    hold_the_ports();
    hold_the_clock();
    hold_the_memory();
    hold_the_limit();
    hold_a_card();
    microkit_notify(KEEPER);

    for (;;) {
        stack_wait(UINT64_MAX);
    }
}

void init(void)
{
    static const StackClient client = {main_of_self, changed};

    host_start(&client);
}

void notified(microkit_channel ch)
{
    (void) ch;

    host_loop();
}
