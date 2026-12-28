/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Where the machine's address comes from (components/tcpip/address.c, with
 * dhcp.c and arp.c, ADR-700). The network around it is played here, by a clock
 * of the test's own: a server that answers, refuses, is silent or talks
 * nonsense, and other machines that have the address already. What the machine
 * sends is read here from the standards' own layouts, not by its code.
 */

#include "address.h"
#include "dhcp.h"
#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IP(a, b, c, d) ((uint32_t) (a) << 24 | (b) << 16 | (c) << 8 | (d))
#define MS 1000000ULL
#define SECOND 1000000000ULL

#define DISCOVER 1
#define OFFER 2
#define REQUEST 3
#define DECLINE 4
#define ACK 5
#define NAK 6
#define RELEASE 7

/* A frame with a DHCP message, whose options begin where the fixed part ends. */
#define UDP 34U
#define MESSAGE 42U
#define OPTIONS (MESSAGE + 240U)
#define FRAME_ROOM 700U

static const uint8_t machine[6] = {0x52, 0x54, 0x00, 0x95, 0x00, 0x01};
static const uint8_t server_card[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x01};
static const uint8_t other_card[6] = {0x02, 0x00, 0x00, 0x00, 0x00, 0x99};
static const uint8_t everybody[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};

#define SERVER IP(10, 0, 0, 1)
#define LENT IP(10, 0, 0, 50)

typedef struct
{
    uint64_t at;
    uint32_t length;
    uint8_t bytes[FRAME_ROOM];
} Sent;

/* What the machine has sent, the newest last; how many there were is kept past the room. */
#define SENT_ROOM 512U
static Sent sent[SENT_ROOM];
static uint32_t sent_count;

static uint64_t clock_now;
static uint32_t seed;
/* All numbers the machine is given are the least there are, or the most, unless they are to differ.
 */
typedef enum
{
    RandomVaries,
    RandomLeast,
    RandomMost
} random_t;
static random_t random_kind;

static uint32_t changes;
static uint32_t taken_told;
static uint8_t taken_by[6];
static NetAddress taken_address;

static void take_frame(const uint8_t *frame, uint32_t length)
{
    Sent *next = &sent[sent_count++ % SENT_ROOM];

    next->at = clock_now;
    next->length = length;
    memset(next->bytes, 0, sizeof(next->bytes));
    memcpy(next->bytes, frame, length < FRAME_ROOM ? length : FRAME_ROOM);
}

static uint64_t now(void)
{
    return clock_now;
}

static uint32_t next_random(void)
{
    seed = seed * 1664525U + 1013904223U;

    return seed >> 8;
}

static uint32_t random_below(uint32_t below)
{
    /* A conversation's number, which has to be another one each time. */
    if (below == UINT32_MAX) {
        return next_random();
    }

    switch (random_kind) {
    case RandomLeast:
        return 0;
    case RandomMost:
        return below - 1U;
    default:
        return next_random() % below;
    }
}

static void changed(void)
{
    changes++;
}

static void taken(const NetAddress *address, const uint8_t *by)
{
    taken_told++;
    taken_address = *address;
    memcpy(taken_by, by, sizeof(taken_by));
}

static const AddressClient client = {take_frame, now, random_below, changed, taken};

static const NetConfiguration nothing_typed;

static uint32_t get(const uint8_t *at, uint32_t bytes)
{
    uint32_t value = 0;

    while (bytes-- != 0) {
        value = value << 8 | *at++;
    }

    return value;
}

static void put(uint8_t *at, uint32_t value, uint32_t bytes)
{
    while (bytes-- != 0) {
        at[bytes] = (uint8_t) value;
        value >>= 8;
    }
}

static uint32_t number_of(const NetAddress *address)
{
    return address->family == NET_FAMILY_IPV4 && address->length == 4 ? get(address->bytes, 4) : 0;
}

/* The machine's turns until so much time has gone by. */
static void go_on(uint64_t time)
{
    uint64_t end = clock_now + time;
    uint32_t turns = 0;

    for (;;) {
        uint64_t next = address_serve();

        if (next > end) {
            break;
        }
        if (next > clock_now) {
            clock_now = next;
            turns = 0;
        } else if (++turns > 8U) {
            host_expect("a turn ends, and says when the next is due", false);
            break;
        }
    }
    clock_now = end;
}

static void begin(random_t random)
{
    sent_count = 0;
    changes = 0;
    taken_told = 0;
    clock_now = 5U * SECOND;
    seed = 7;
    random_kind = random;
    address_start(machine, &client);
}

static const Sent *last(void)
{
    return &sent[(sent_count - 1U) % SENT_ROOM];
}

/* The value of an option in a message the machine sent, or NULL. */
static const uint8_t *option(const Sent *frame, uint32_t wanted, uint32_t *size)
{
    for (uint32_t at = OPTIONS; at + 1U < frame->length && frame->bytes[at] != 255;) {
        if (frame->bytes[at] == 0) {
            at++;
            continue;
        }
        if (frame->bytes[at] == wanted) {
            *size = frame->bytes[at + 1U];
            return &frame->bytes[at + 2U];
        }
        at += 2U + frame->bytes[at + 1U];
    }

    return NULL;
}

static uint32_t option_number(const Sent *frame, uint32_t wanted)
{
    uint32_t size = 0;
    const uint8_t *value = option(frame, wanted, &size);

    return value != NULL && size <= 4U ? get(value, size) : 0;
}

/* Which DHCP message it is, or 0. */
static uint32_t kind_of(const Sent *frame)
{
    if (frame->length < OPTIONS || get(frame->bytes + 12, 2) != 0x0800 ||
        get(frame->bytes + UDP + 2U, 2) != 67) {
        return 0;
    }

    return option_number(frame, 53);
}

static bool has_option(const Sent *frame, uint32_t wanted)
{
    uint32_t size;

    return option(frame, wanted, &size) != NULL;
}

/* An ARP request, for IPv4's addresses on Ethernet. */
static bool is_arp(const Sent *frame, uint32_t sender, uint32_t target)
{
    return frame->length == 42U && get(frame->bytes + 12, 4) == 0x08060001 &&
           get(frame->bytes + 16, 4) == 0x08000604 && get(frame->bytes + 20, 2) == 1 &&
           get(frame->bytes + 28, 4) == sender && get(frame->bytes + 38, 4) == target;
}

/* How many frames of those since @p from are such a one, and when the last of them was sent. */
static uint32_t count_kind(uint32_t from, uint32_t kind, uint64_t *last_at)
{
    uint32_t count = 0;

    for (uint32_t i = from; i < sent_count; i++) {
        if (kind_of(&sent[i % SENT_ROOM]) == kind) {
            count++;
            *last_at = sent[i % SENT_ROOM].at;
        }
    }

    return count;
}

static uint32_t count_arp(uint32_t from, uint32_t sender, uint32_t target)
{
    uint32_t count = 0;

    for (uint32_t i = from; i < sent_count; i++) {
        count += is_arp(&sent[i % SENT_ROOM], sender, target);
    }

    return count;
}

static uint32_t sum_of(uint32_t sum, const uint8_t *bytes, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        sum += i % 2U == 0 ? (uint32_t) bytes[i] << 8 : bytes[i];
    }
    while (sum > 0xFFFF) {
        sum = (sum >> 16) + (sum & 0xFFFF);
    }

    return sum;
}

static bool sums_right(const uint8_t *frame)
{
    uint32_t length = get(frame + UDP + 4U, 2);

    return sum_of(0, frame + 14, 20) == 0xFFFF &&
           sum_of(sum_of(17U + length, frame + 26, 8), frame + UDP, length) == 0xFFFF;
}

/* What a server says; 0 for what it leaves out. */
typedef struct
{
    uint32_t kind;
    uint32_t address;
    uint32_t server;
    uint32_t mask;
    uint32_t gateway;
    uint32_t names[4];
    uint32_t lease;
    uint32_t renew;
    uint32_t rebind;
    const char *domain;
    uint32_t domain_length;
} Said;

static const Said plain = {
    .address = LENT,
    .server = SERVER,
    .mask = IP(255, 255, 255, 0),
    .gateway = IP(10, 0, 0, 1),
    .names = {IP(10, 0, 0, 2), IP(10, 0, 0, 3)},
    .lease = 3600,
};

/* Both checksums as they are to be. */
static void seal(uint8_t *frame)
{
    uint32_t length = get(frame + UDP + 4U, 2);

    put(frame + 24, 0, 2);
    put(frame + 24, ~sum_of(0, frame + 14, 20) & 0xFFFF, 2);
    put(frame + UDP + 6U, 0, 2);

    uint32_t sum = ~sum_of(sum_of(17U + length, frame + 26, 8), frame + UDP, length) & 0xFFFF;

    put(frame + UDP + 6U, sum == 0 ? 0xFFFF : sum, 2);
}

static uint32_t put_option(uint8_t *frame, uint32_t at, uint32_t option, const uint32_t *values,
                           uint32_t count)
{
    if (count == 0 || values[0] == 0) {
        return at;
    }
    frame[at] = (uint8_t) option;
    frame[at + 1U] = (uint8_t) (4U * count);
    for (uint32_t i = 0; i < count; i++) {
        put(frame + at + 2U + 4U * i, values[i], 4);
    }

    return at + 2U + 4U * count;
}

/* The lengths and the checksums for a message that ends at @p end. */
static uint32_t finish(uint8_t *frame, uint32_t end)
{
    put(frame + 16, end - 14U, 2);
    put(frame + UDP + 4U, end - UDP, 2);
    seal(frame);

    return end;
}

/* The DHCP message the machine sent last. */
static const Sent *last_question(void)
{
    uint32_t at = sent_count - 1U;

    while (at != 0 && sent_count - at < SENT_ROOM && kind_of(&sent[at % SENT_ROOM]) == 0) {
        at--;
    }

    return &sent[at % SENT_ROOM];
}

/* An answer to the question the machine asked last. */
static uint32_t make(uint8_t *frame, uint32_t kind, const Said *said)
{
    const Sent *question = last_question();
    uint32_t names = 0;

    memset(frame, 0, FRAME_ROOM);
    memcpy(frame, machine, 6);
    memcpy(frame + 6, server_card, 6);
    put(frame + 12, 0x0800, 2);
    frame[14] = 0x45;
    frame[22] = 64;
    frame[23] = 17;
    put(frame + 26, said->server, 4);
    put(frame + 30, said->address, 4);
    put(frame + UDP, 67, 2);
    put(frame + UDP + 2U, 68, 2);
    frame[MESSAGE] = 2;
    frame[MESSAGE + 1U] = 1;
    frame[MESSAGE + 2U] = 6;
    memcpy(frame + MESSAGE + 4U, question->bytes + MESSAGE + 4U, 4);
    put(frame + MESSAGE + 16U, said->address, 4);
    memcpy(frame + MESSAGE + 28U, machine, 6);
    put(frame + MESSAGE + 236U, 0x63825363, 4);

    uint32_t at = OPTIONS;

    frame[at++] = 53;
    frame[at++] = 1;
    frame[at++] = (uint8_t) kind;
    while (names < 4U && said->names[names] != 0) {
        names++;
    }
    at = put_option(frame, at, 54, &said->server, 1);
    at = put_option(frame, at, 1, &said->mask, 1);
    at = put_option(frame, at, 3, &said->gateway, 1);
    at = put_option(frame, at, 6, said->names, names);
    if (said->domain != NULL) {
        frame[at++] = 15;
        frame[at++] = (uint8_t) said->domain_length;
        memcpy(frame + at, said->domain, said->domain_length);
        at += said->domain_length;
    }
    at = put_option(frame, at, 51, &said->lease, 1);
    at = put_option(frame, at, 58, &said->renew, 1);
    at = put_option(frame, at, 59, &said->rebind, 1);
    frame[at++] = 255;

    return finish(frame, at);
}

/* A frame as it comes: of just its own length, so that a look past it can be caught. */
static bool arrive(const uint8_t *frame, uint32_t length)
{
    uint8_t *alone = malloc(length != 0 ? length : 1U);

    memcpy(alone, frame, length);

    bool taken_here = address_frame(alone, length);

    free(alone);

    return taken_here;
}

static bool answer(uint32_t kind, const Said *said)
{
    uint8_t frame[FRAME_ROOM];

    return arrive(frame, make(frame, kind, said));
}

static void make_arp(uint8_t frame[60], const uint8_t *card, uint32_t operation, uint32_t sender,
                     uint32_t target)
{
    memset(frame, 0, 60);
    memcpy(frame, everybody, 6);
    memcpy(frame + 6, card, 6);
    put(frame + 12, 0x0806, 2);
    put(frame + 14, 1, 2);
    put(frame + 16, 0x0800, 2);
    frame[18] = 6;
    frame[19] = 4;
    put(frame + 20, operation, 2);
    memcpy(frame + 22, card, 6);
    put(frame + 28, sender, 4);
    put(frame + 38, target, 4);
}

static bool arp_from(const uint8_t *card, uint32_t operation, uint32_t sender, uint32_t target)
{
    uint8_t frame[60];

    make_arp(frame, card, operation, sender, target);

    return arrive(frame, sizeof(frame));
}

static uint32_t address_now(void)
{
    NetConfiguration in_use;

    (void) address_in_use(&in_use);

    return number_of(&in_use.address);
}

static uint32_t from_now(void)
{
    NetConfiguration in_use;

    return address_in_use(&in_use);
}

/* The cable in, and the whole of the first exchange, with the address in use at its end. */
static void get_lease(const Said *said)
{
    address_link(true);
    go_on(0);
    (void) answer(OFFER, said);
    go_on(0);
    (void) answer(ACK, said);
    go_on(500U * MS);
}

static void test_first_lease(void)
{
    NetConfiguration in_use;
    uint32_t size = 0;

    begin(RandomVaries);
    go_on(60U * SECOND);
    host_expect_u32("nothing is sent before there is a link", sent_count, 0);

    address_link(true);
    go_on(0);
    host_expect_u32("a server is looked for at once", sent_count, 1);

    const Sent *discover = &sent[0];
    const uint8_t *frame = discover->bytes;
    const uint8_t *wishes = option(discover, 55, &size);

    host_expect_u32("by a DISCOVER", kind_of(discover), DISCOVER);
    host_expect_u32("as long as BOOTP's own", discover->length, 342);
    host_expect("to everybody", memcmp(frame, everybody, 6) == 0);
    host_expect("from the card", memcmp(frame + 6, machine, 6) == 0);
    host_expect_u32("with a plain IP header", frame[14], 0x45);
    host_expect_u32("of the frame's length", get(frame + 16, 2), 342 - 14);
    host_expect_u32("not a piece of one", get(frame + 20, 2) & 0x3FFF, 0);
    host_expect("that lives for a while", frame[22] >= 16);
    host_expect_u32("from no address", get(frame + 26, 4), 0);
    host_expect_u32("to all of them", get(frame + 30, 4), 0xFFFFFFFF);
    host_expect_u32("from the clients' port", get(frame + UDP, 2), 68);
    host_expect_u32("whose datagram has its length", get(frame + UDP + 4U, 2), 342 - 34);
    host_expect("and both checksums", sums_right(frame));
    host_expect_u32("it is a question about Ethernet", get(frame + MESSAGE, 4), 0x01010600);
    host_expect_u32("just begun", get(frame + MESSAGE + 8U, 2), 0);
    host_expect_u32("which may be answered to the card alone", get(frame + MESSAGE + 10U, 2), 0);
    host_expect_u32("from a machine with no address", get(frame + MESSAGE + 12U, 4), 0);
    host_expect("named by its card", memcmp(frame + MESSAGE + 28U, machine, 6) == 0);
    host_expect_u32("with DHCP's mark", get(frame + MESSAGE + 236U, 4), 0x63825363);
    host_expect("that wants a mask, a router, name servers and a domain",
                size == 4U && wishes[0] == 1 && wishes[1] == 3 && wishes[2] == 6 &&
                    wishes[3] == 15);
    host_expect("and no address in particular, of no server",
                !has_option(discover, 50) && !has_option(discover, 54));
    host_expect_u32("and that says where its wishes end", frame[OPTIONS + 9U], 255);

    host_expect("an offer is for nobody else", answer(OFFER, &plain));
    go_on(0);
    host_expect_u32("it is taken at once", sent_count, 2);
    host_expect_u32("by a REQUEST", kind_of(last()), REQUEST);
    host_expect_u32("in the same conversation", get(last()->bytes + MESSAGE + 4U, 4),
                    get(frame + MESSAGE + 4U, 4));
    host_expect_u32("for the address offered", option_number(last(), 50), LENT);
    host_expect_u32("of the server that did", option_number(last(), 54), SERVER);
    host_expect_u32("from no address yet", get(last()->bytes + MESSAGE + 12U, 4), 0);
    host_expect("told to all servers", memcmp(last()->bytes, everybody, 6) == 0 &&
                                           get(last()->bytes + 30, 4) == 0xFFFFFFFF);
    host_expect("with its checksums", sums_right(last()->bytes));

    (void) answer(ACK, &plain);
    go_on(0);
    host_expect("what is given is asked for first", is_arp(last(), 0, LENT));
    host_expect("of everybody", memcmp(last()->bytes, everybody, 6) == 0);
    host_expect("by the card", memcmp(last()->bytes + 6, machine, 6) == 0 &&
                                   memcmp(last()->bytes + 22, machine, 6) == 0);
    host_expect("whom it is of is not known", get(last()->bytes + 32, 4) == 0);
    host_expect_u32("and not used yet", address_now(), 0);
    go_on(499U * MS);
    host_expect_u32("it is asked for twice", count_arp(0, 0, LENT), 2);
    host_expect_u32("and used by nobody before that is over", address_now(), 0);
    host_expect_u32("which nobody is told", changes, 0);
    go_on(1U * MS);

    host_expect_u32("then it is used", address_in_use(&in_use), NET_FROM_LEASE);
    host_expect_u32("the address", number_of(&in_use.address), LENT);
    host_expect_u32("its network", in_use.prefix, 24);
    host_expect_u32("the way out", number_of(&in_use.gateway), IP(10, 0, 0, 1));
    host_expect_u32("a name server", number_of(&in_use.name_servers[0]), IP(10, 0, 0, 2));
    host_expect_u32("and another", number_of(&in_use.name_servers[1]), IP(10, 0, 0, 3));
    host_expect_u32("and no third", in_use.name_servers[2].family, 0);
    host_expect_u32("as is told once", changes, 1);
    host_expect_u32("the others are told at once", count_arp(0, LENT, LENT), 1);
    go_on(1999U * MS);
    host_expect_u32("not again too soon", count_arp(0, LENT, LENT), 1);
    go_on(1U * MS);
    host_expect_u32("and once more", count_arp(0, LENT, LENT), 2);
    go_on(600U * SECOND);
    host_expect_u32("then it is quiet", sent_count, 6);
}

/* A server that is silent is asked again, ever later, as RFC 2131 has it. */
static void test_silence(void)
{
    static const uint32_t waits[] = {4, 8, 16, 32, 64, 64, 64};

    for (random_t random = RandomLeast; random <= RandomMost; random++) {
        uint64_t before = 0;
        uint32_t asked = 0;

        begin(random);
        address_link(true);
        go_on(0);
        host_expect_u32("a machine just started knows of no address", option_number(last(), 50), 0);
        go_on(300U * SECOND);
        for (uint32_t i = 0; i < sent_count && asked <= 7U; i++) {
            if (kind_of(&sent[i]) != DISCOVER) {
                continue;
            }
            if (asked != 0) {
                uint64_t second = random == RandomLeast ? (uint64_t) -1 : 1;

                host_expect_u64("it is asked again after a while", sent[i].at - before,
                                (waits[asked - 1U] + second) * SECOND);
                host_expect("in the same conversation",
                            memcmp(&sent[i].bytes[MESSAGE + 4U], &sent[0].bytes[MESSAGE + 4U], 4) ==
                                0);
            }
            before = sent[i].at;
            asked++;
        }
        host_expect("for as long as it takes", asked >= 7U);
    }

    uint64_t at = 0;

    begin(RandomVaries);
    address_link(true);
    go_on(100U * SECOND);

    uint32_t waited = get(last()->bytes + MESSAGE + 8U, 2);

    (void) count_kind(0, DISCOVER, &at);
    for (uint32_t i = 0; i < sent_count; i++) {
        if (kind_of(&sent[i]) == DISCOVER && sent[i].at == at) {
            waited = get(sent[i].bytes + MESSAGE + 8U, 2);
        }
    }
    host_expect("a question says for how long", waited >= (at / SECOND - 5U) * 9U / 10U &&
                                                    waited <= at / SECOND - 5U && waited != 0);
    go_on(80000U * SECOND);
    host_expect_u32("as far as there is room for it", get(last_question()->bytes + MESSAGE + 8U, 2),
                    0xFFFF);
}

/* The server that offered an address says nothing more: another may do. */
static void test_no_word_after_offer(void)
{
    uint64_t at = 0;

    begin(RandomMost);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(13U * SECOND);
    host_expect_u32("a REQUEST is repeated once", count_kind(0, REQUEST, &at), 2);
    host_expect_u64("after a while", at - sent[0].at, 5U * SECOND);
    go_on(1U * SECOND);
    host_expect_u32("then any server is asked", count_kind(0, DISCOVER, &at), 2);
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(1U * SECOND);
    host_expect_u32("whose lease is as good", address_now(), LENT);

    /* One that offers for ever, and never means it. */
    begin(RandomVaries);
    address_link(true);
    go_on(0);
    for (uint32_t i = 0; i < 400U; i++) {
        if (kind_of(last()) == DISCOVER) {
            (void) answer(OFFER, &plain);
        }
        go_on(100U * MS);
    }
    host_expect_u32("the machine helps itself in the end", from_now(), NET_FROM_ITSELF);

    const Sent *again = NULL;

    for (uint32_t i = 1; i < sent_count && again == NULL; i++) {
        again = kind_of(&sent[i]) == DISCOVER ? &sent[i] : NULL;
    }
    host_expect("and each search is a conversation of its own",
                again != NULL &&
                    memcmp(&again->bytes[MESSAGE + 4U], &sent[0].bytes[MESSAGE + 4U], 4) != 0);
}

/* Answers that come when they are not waited for. */
static void test_out_of_turn(void)
{
    begin(RandomLeast);
    address_link(true);
    go_on(0);
    (void) answer(ACK, &plain);
    (void) answer(NAK, &plain);
    go_on(0);
    host_expect_u32("what was not asked for is no offer", sent_count, 1);

    (void) answer(OFFER, &plain);
    (void) answer(ACK, &plain);
    go_on(0);
    host_expect_u32("a lease before the request for it is none", kind_of(last()), REQUEST);
    (void) answer(ACK, &plain);
    go_on(400U * MS);
    (void) answer(ACK, &plain);
    (void) answer(NAK, &plain);
    go_on(100U * MS);
    host_expect_u32("an answer twice changes nothing", address_now(), LENT);
    (void) answer(NAK, &plain);
    (void) answer(ACK, &plain);
    (void) answer(OFFER, &plain);
    go_on(1U * SECOND);
    host_expect_u32("nor does one that is late", address_now(), LENT);
    host_expect_u32("or makes the machine say a thing", kind_of(last()), 0);
}

static void test_renewal(void)
{
    uint64_t at = 0;
    uint64_t requested;
    uint32_t waited;

    begin(RandomLeast);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);
    requested = clock_now;
    go_on(2U * SECOND);
    (void) answer(ACK, &plain);
    go_on(10U * SECOND);

    uint32_t before = sent_count;

    changes = 0;
    go_on(1787U * SECOND);
    host_expect_u32("a lease is left alone", sent_count, before);
    go_on(1U * SECOND);
    host_expect_u32("until half of it is over", sent_count, before + 1U);
    host_expect_u64("counted from when it was asked for", last()->at - requested, 1800U * SECOND);
    host_expect_u32("then it is asked for again", kind_of(last()), REQUEST);
    host_expect("of the server that gave it", memcmp(last()->bytes, server_card, 6) == 0);
    host_expect_u32("by its address", get(last()->bytes + 30, 4), SERVER);
    host_expect_u32("from the one it is about", get(last()->bytes + 26, 4), LENT);
    host_expect_u32("which the message says too", get(last()->bytes + MESSAGE + 12U, 4), LENT);
    host_expect("and not as a wish, nor to one of several",
                !has_option(last(), 50) && !has_option(last(), 54));
    host_expect("with its checksums", sums_right(last()->bytes));

    go_on(3U * SECOND);
    (void) answer(ACK, &plain);
    go_on(1U * SECOND);
    host_expect_u32("more time changes nothing", changes, 0);
    host_expect_u32("and is not looked at again", sent_count, before + 1U);
    go_on(1795U * SECOND);
    host_expect_u32("it is as long as the first", sent_count, before + 1U);
    go_on(1U * SECOND);
    host_expect_u32("and renewed as it was", count_kind(before, REQUEST, &at), 2);
    host_expect_u64("counted from its own question", at - requested, 3600U * SECOND);

    Said other = plain;

    other.names[0] = IP(10, 0, 0, 9);
    (void) answer(ACK, &other);
    host_expect_u32("what else is new with it is told", changes, 1);

    /* The first request may be the one that was heard, so the time counts from there. */
    begin(RandomLeast);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);
    requested = clock_now;
    go_on(3500U * MS);
    host_expect_u32("a request is repeated", count_kind(0, REQUEST, &at), 2);
    (void) answer(ACK, &plain);
    go_on(1799U * SECOND);
    (void) count_kind(0, REQUEST, &at);
    host_expect_u64("and the lease as old as the first", at - requested, 1800U * SECOND);

    /* An answer to an earlier question is as old as that one. */
    uint8_t late[FRAME_ROOM];
    uint32_t length = make(late, ACK, &plain);

    go_on(675U * SECOND);
    host_expect_u32("a silent server is asked again", count_kind(0, REQUEST, &at), 4);
    waited = get(last()->bytes + MESSAGE + 8U, 2);
    host_expect("and told for how long by now", waited > 600U && waited <= 675U);
    (void) arrive(late, length);
    go_on(400U * SECOND);
    host_expect_u32("what it says to the first question is too late", count_kind(0, REQUEST, &at),
                    5);

    /* Machines switched on together are not to come back together for ever. */
    begin(RandomMost);
    get_lease(&plain);
    before = sent_count;
    go_on(1800U * SECOND);
    (void) count_kind(before, REQUEST, &at);
    host_expect("some ask a little sooner",
                at - sent[1].at < 1700U * SECOND && at - sent[1].at >= 1680U * SECOND);
}

/* Nobody answers when more time is asked for: half of what is left, then all are asked. */
static void test_expiry(void)
{
    static const uint32_t renewals_ms[] = {1800000, 2475000, 2812500, 2981250, 3065625, 3125625};
    static const uint32_t rebindings_ms[] = {3150000, 3375000, 3487500, 3547500};
    uint32_t renewed = 0;
    uint32_t rebound = 0;

    begin(RandomLeast);
    get_lease(&plain);

    uint64_t requested = sent[1].at;
    uint32_t before = sent_count + 1U;

    changes = 0;
    go_on(3599U * SECOND);
    for (uint32_t i = before; i < sent_count; i++) {
        uint64_t at = (sent[i].at - requested) / MS;
        bool to_all = memcmp(sent[i].bytes, everybody, 6) == 0;

        if (to_all && rebound < 4U) {
            host_expect_u64("all servers are asked", at, rebindings_ms[rebound++]);
            host_expect_u32("by no address", get(sent[i].bytes + 30, 4), 0xFFFFFFFF);
        } else if (!to_all && renewed < 6U) {
            host_expect_u64("the one that gave it is asked", at, renewals_ms[renewed++]);
        } else {
            host_expect("and nothing else is", false);
        }
        host_expect_u32("from the address there is", get(sent[i].bytes + MESSAGE + 12U, 4), LENT);
    }
    host_expect_u32("the one that gave it is asked six times", renewed, 6);
    host_expect_u32("all are asked four times", rebound, 4);
    host_expect_u32("while the address is used", address_now(), LENT);
    host_expect_u32("and nobody hears of it", changes, 0);

    go_on(500U * MS);
    host_expect_u32("to the end of the lease", address_now(), 0);
    host_expect_u32("which is told", changes, 1);
    host_expect_u32("then a server is looked for", kind_of(last()), DISCOVER);
    host_expect_u32("for the same address, if it may be", option_number(last(), 50), LENT);
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(1U * SECOND);
    host_expect_u32("and it may", address_now(), LENT);

    /* One that answers when all are asked, though it did not give the lease. */
    Said other = plain;

    other.server = IP(10, 0, 0, 7);
    begin(RandomLeast);
    get_lease(&plain);
    go_on(3151U * SECOND);
    host_expect("all are asked in the end", memcmp(last()->bytes, everybody, 6) == 0);
    (void) answer(ACK, &other);
    go_on(1801U * SECOND);
    host_expect_u32("another server may give more time", address_now(), LENT);
    host_expect_u32("and is the one asked from then on", get(last()->bytes + 30, 4),
                    IP(10, 0, 0, 7));
}

static void test_server_times(void)
{
    Said said = plain;
    uint64_t at = 0;

    said.renew = 100;
    said.rebind = 200;
    begin(RandomLeast);
    get_lease(&said);

    uint64_t requested = sent[1].at;
    uint32_t before = sent_count;

    go_on(201U * SECOND);
    host_expect_u32("a server may say when to ask again", count_kind(before, REQUEST, &at), 3);
    host_expect_u64("and when to ask all", at - requested, 200U * SECOND);
    host_expect("which is done", memcmp(last()->bytes, everybody, 6) == 0);

    /* Times that make no sense count for nothing. */
    static const uint32_t odd[][2] = {{200, 100}, {100, 100}, {100, 3600}, {100, 0}, {0, 200}};

    for (uint32_t i = 0; i < 5U; i++) {
        said.renew = odd[i][0];
        said.rebind = odd[i][1];
        begin(RandomLeast);
        get_lease(&said);
        before = sent_count + 1U;
        go_on(1799U * SECOND);
        host_expect_u32("nonsense is not heeded", sent_count, before);
        go_on(1U * SECOND);
        host_expect_u32("and half the lease is", sent_count, before + 1U);
    }

    said = plain;
    said.lease = 0xFFFFFFFF;
    begin(RandomLeast);
    get_lease(&said);
    before = sent_count + 1U;
    go_on(400ULL * 86400U * SECOND);
    host_expect_u32("a lease without an end is not renewed", sent_count, before);
    host_expect_u32("nor lost", address_now(), LENT);

    said.lease = 0;
    begin(RandomLeast);
    get_lease(&said);
    go_on(1800U * SECOND);
    host_expect_u32("one of no length is an hour's", kind_of(last()), REQUEST);
    go_on(1801U * SECOND);
    host_expect_u32("and ends with it", address_now(), 0);

    /* The shortest there can be: it is asked for again and again, but no more than that. */
    said.lease = 1;
    begin(RandomLeast);
    get_lease(&said);
    before = sent_count;
    for (uint32_t i = 0; i < 400U; i++) {
        go_on(100U * MS);
        if (kind_of(last()) == REQUEST) {
            (void) answer(ACK, &said);
        }
    }
    host_expect("a lease of a second is no flood", sent_count - before < 120U);
    host_expect_u32("and can be held", address_now(), LENT);
}

static void test_refusal(void)
{
    uint64_t at = 0;

    begin(RandomLeast);
    get_lease(&plain);
    go_on(1800U * SECOND);
    changes = 0;
    (void) answer(NAK, &plain);
    host_expect_u32("a lease refused is over at once", address_now(), 0);
    host_expect_u32("as is told", changes, 1);
    go_on(0);
    host_expect_u32("and another looked for", kind_of(last()), DISCOVER);
    host_expect_u32("any there is", option_number(last(), 50), 0);

    /* What was in vain before the lease is forgotten by then. */
    begin(RandomLeast);
    address_link(true);
    go_on(4U * SECOND);
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(1801U * SECOND);
    (void) answer(NAK, &plain);
    go_on(0);
    host_expect_u32("a new search does not wait for an old one", kind_of(last()), DISCOVER);

    /* Refused time after time, by a server that offers all the same. */
    begin(RandomLeast);
    address_link(true);
    go_on(0);
    for (uint32_t i = 0; i < 2000U; i++) {
        uint32_t kind = kind_of(last());

        if (kind == DISCOVER || kind == REQUEST) {
            (void) answer(kind == DISCOVER ? OFFER : NAK, &plain);
        }
        go_on(100U * MS);
    }
    host_expect("a server that takes its word back is not asked without end",
                count_kind(0, DISCOVER, &at) < 9U);
    host_expect_u32("and the machine helps itself meanwhile", from_now(), NET_FROM_ITSELF);

    begin(RandomLeast);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);

    Said other = plain;

    other.server = IP(10, 0, 0, 7);
    (void) answer(NAK, &other);
    (void) answer(ACK, &other);
    go_on(1U * SECOND);
    host_expect_u32("a server that was not asked has no say", count_arp(0, 0, LENT), 0);
    (void) answer(ACK, &plain);
    go_on(1U * SECOND);
    host_expect_u32("the one that was has", address_now(), LENT);
}

static void test_cable(void)
{
    uint64_t at = 0;

    begin(RandomLeast);
    address_link(true);
    go_on(4U * SECOND);
    (void) answer(OFFER, &plain);
    go_on(0);
    host_expect("a request says for how long the search was",
                get(last()->bytes + MESSAGE + 8U, 2) != 0);
    (void) answer(ACK, &plain);
    go_on(10U * SECOND);
    changes = 0;

    uint32_t before = sent_count;

    address_link(false);
    go_on(100U * SECOND);
    host_expect_u32("with the cable out nothing is sent", sent_count, before);
    host_expect_u32("and the address stays", address_now(), LENT);
    address_link(true);
    go_on(0);
    host_expect_u32("with it in, the server is asked", kind_of(last()), REQUEST);
    host_expect("whichever it is", memcmp(last()->bytes, everybody, 6) == 0);
    host_expect_u32("whether the address is right here", option_number(last(), 50), LENT);
    host_expect("as one lent before", !has_option(last(), 54));
    host_expect_u32("by a question just begun", get(last()->bytes + MESSAGE + 8U, 2), 0);
    host_expect_u32("not as one that is right", get(last()->bytes + MESSAGE + 12U, 4), 0);
    host_expect_u32("it is used meanwhile", address_now(), LENT);
    (void) answer(ACK, &plain);
    go_on(3U * SECOND);
    host_expect_u32("others are asked for it again", count_arp(before, 0, LENT), 2);
    host_expect_u32("and told again", count_arp(before, LENT, LENT), 2);
    host_expect_u32("nothing has changed", changes, 0);

    /* Another network, whose server knows better. */
    address_link(false);
    address_link(true);
    go_on(0);
    (void) answer(NAK, &plain);
    go_on(0);
    host_expect_u32("an address from elsewhere goes", address_now(), 0);
    host_expect_u32("and one of here is looked for", kind_of(last()), DISCOVER);

    /* Another network, whose server says nothing of an address it does not know. */
    Said there = plain;

    there.address = IP(192, 168, 1, 20);
    there.server = IP(192, 168, 1, 1);
    there.gateway = IP(192, 168, 1, 1);
    begin(RandomLeast);
    get_lease(&plain);
    address_link(false);
    address_link(true);
    before = sent_count;
    go_on(10U * SECOND);
    host_expect_u32("a silent server is asked twice", count_kind(before, REQUEST, &at), 2);
    host_expect_u32("then for any address", count_kind(before, DISCOVER, &at), 1);
    host_expect_u32("while the old one is kept", address_now(), LENT);
    changes = 0;
    (void) answer(OFFER, &there);
    go_on(0);
    (void) answer(ACK, &there);
    go_on(1U * SECOND);
    host_expect_u32("until there is one of here", address_now(), IP(192, 168, 1, 20));
    host_expect_u32("which takes its place", changes, 1);

    begin(RandomLeast);
    get_lease(&plain);
    address_link(false);
    before = sent_count;
    go_on(3601U * SECOND);
    host_expect_u32("a lease ends with the cable out too", address_now(), 0);
    host_expect_u32("and nobody is asked then", sent_count, before);
    address_link(true);
    go_on(0);
    host_expect_u32("and is asked for anew", kind_of(last()), DISCOVER);

    /* Another network, where another machine has it. */
    begin(RandomLeast);
    get_lease(&plain);
    address_link(false);
    address_link(true);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(100U * MS);
    before = sent_count;
    host_expect("one that looks at an address in use is the stack's to answer",
                !arp_from(other_card, 1, 0, LENT));
    host_expect_u32("and does not have it", address_now(), LENT);
    (void) arp_from(other_card, 2, LENT, 0);
    host_expect_u32("one that has it does", address_now(), 0);
    host_expect_u32("as the server hears", count_kind(before, DECLINE, &at), 1);

    /* In the middle of the first exchange. */
    begin(RandomLeast);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(100U * MS);
    address_link(false);
    go_on(60U * SECOND);
    host_expect_u32("a candidate is no address without a link", address_now(), 0);
    address_link(true);
    go_on(0);
    host_expect_u32("the search begins again", kind_of(last()), DISCOVER);
    host_expect_u32("where it was", option_number(last(), 50), LENT);
}

/* Is it one that a machine may take by itself (RFC 3927, 2.1)? */
static bool is_own(uint32_t address)
{
    return address >= IP(169, 254, 1, 0) && address <= IP(169, 254, 254, 255);
}

static uint32_t own_after_silence(const uint8_t *card)
{
    begin(RandomVaries);
    address_start(card, &client);
    address_link(true);
    go_on(30U * SECOND);

    return address_now();
}

static void test_own_address(void)
{
    static const uint8_t another[6] = {0x52, 0x54, 0x00, 0x95, 0x00, 0x02};
    NetConfiguration in_use;
    uint64_t at = 0;

    begin(RandomLeast);
    address_link(true);
    go_on(9999U * MS);
    host_expect_u32("a server has some time to answer", sent_count, 2);
    go_on(1U * MS);

    uint32_t own = get(last()->bytes + 38, 4);

    host_expect("then the machine picks an address", is_own(own) && is_arp(last(), 0, own));
    go_on(1999U * MS);
    host_expect_u32("asks for it", count_arp(0, 0, own), 2);
    go_on(1U * MS);
    host_expect_u32("three times", count_arp(0, 0, own), 3);
    go_on(1999U * MS);
    host_expect_u32("waits for the last answer", address_now(), 0);
    go_on(1U * MS);
    host_expect_u32("and uses it", address_in_use(&in_use), NET_FROM_ITSELF);
    host_expect_u32("just as it is", number_of(&in_use.address), own);
    host_expect_u32("in its own network", in_use.prefix, 16);
    host_expect("which leads nowhere else",
                in_use.gateway.family == 0 && in_use.name_servers[0].family == 0);
    host_expect_u32("the others are told", count_arp(0, own, own), 1);

    uint32_t before = sent_count;

    go_on(200U * SECOND);
    host_expect("a server is looked for all the same", count_kind(before, DISCOVER, &at) >= 3U);
    changes = 0;
    while (kind_of(last()) != DISCOVER) {
        go_on(100U * MS);
    }
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(100U * MS);
    host_expect_u32("the address is used until there is a better one", address_now(), own);
    go_on(1U * SECOND);
    host_expect_u32("then that one is", from_now(), NET_FROM_LEASE);
    host_expect_u32("at one stroke", changes, 1);

    begin(RandomMost);
    address_link(true);
    go_on(14U * SECOND + 999U * MS);
    host_expect_u32("two silences are at most 14 seconds, and one more before the first question",
                    count_arp(0, 0, own), 0);
    go_on(6U * SECOND);
    host_expect_u32("the questions are at most two seconds apart", count_arp(0, 0, own), 3);
    host_expect_u32("and the last has two for an answer", address_now(), 0);
    go_on(2U * SECOND);
    host_expect_u32("the address does not depend on chance", address_now(), own);

    host_expect_u32("it is the same at every start", own_after_silence(machine), own);
    host_expect("and another one for another card",
                own_after_silence(another) != own && is_own(address_now()));

    /* Another network may have a machine with it. */
    begin(RandomLeast);
    address_link(true);
    go_on(20U * SECOND);
    changes = 0;
    address_link(false);
    address_link(true);
    before = sent_count;
    go_on(5U * SECOND);
    host_expect_u32("it is looked at again when the cable is back", count_arp(before, 0, own), 3);
    host_expect_u32("used all the while", changes, 0);
    host_expect_u32("and a server looked for", count_kind(before, DISCOVER, &at), 2);
}

/* Somebody else has the address the machine is about to use. */
static void test_taken_before(void)
{
    uint64_t at = 0;

    for (uint32_t how = 0; how < 3U; how++) {
        begin(RandomLeast);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &plain);
        go_on(0);
        (void) answer(ACK, &plain);
        go_on(100U * MS);

        /* This machine's own question, as some networks send it back. */
        (void) arp_from(machine, 1, 0, LENT);
        host_expect_u32("its own question is no answer", taken_told, 0);
        (void) arp_from(other_card, 1, IP(10, 0, 0, 9), LENT);
        host_expect_u32("nor is another's search for the address", taken_told, 0);
        (void) arp_from(other_card, 2, 0, LENT);
        host_expect_u32("or an answer of nobody's", taken_told, 0);

        uint32_t before = sent_count;

        switch (how) {
        case 0:
            (void) arp_from(other_card, 2, LENT, 0);
            break;
        case 1:
            (void) arp_from(other_card, 1, LENT, IP(10, 0, 0, 1));
            break;
        default:
            (void) arp_from(other_card, 1, 0, LENT);
            break;
        }
        host_expect_u32("another machine has it, or is about to", taken_told, 1);
        host_expect("which is told by its card",
                    memcmp(taken_by, other_card, 6) == 0 && number_of(&taken_address) == LENT);
        host_expect_u32("the server hears of it", kind_of(&sent[before]), DECLINE);
        host_expect_u32("which address", option_number(&sent[before], 50), LENT);
        host_expect_u32("and that it gave it", option_number(&sent[before], 54), SERVER);
        host_expect_u32("with no word of what the machine has",
                        get(sent[before].bytes + MESSAGE + 12U, 4), 0);
        host_expect("in a message to all", memcmp(sent[before].bytes, everybody, 6) == 0);
        host_expect_u32("that wishes nothing", option_number(&sent[before], 55), 0);
        go_on(9999U * MS);
        host_expect_u32("the machine waits then", sent_count, before + 1U);
        host_expect_u32("with no address", address_now(), 0);
        go_on(1U * MS);
        host_expect_u32("and asks again", kind_of(last()), DISCOVER);
        host_expect_u32("not for that one", option_number(last(), 50), 0);
    }

    /* A server that gives the same address for ever, though it is taken. */
    begin(RandomLeast);
    address_link(true);
    go_on(0);
    for (uint32_t i = 0; i < 6000U; i++) {
        uint32_t kind = kind_of(last());

        if (kind == DISCOVER || kind == REQUEST) {
            (void) answer(kind == DISCOVER ? OFFER : ACK, &plain);
            go_on(0);
        }
        if (is_arp(last(), 0, LENT)) {
            (void) arp_from(other_card, 2, LENT, 0);
        }
        go_on(100U * MS);
    }
    host_expect("it is not asked more than once a minute in the end",
                count_kind(0, DISCOVER, &at) < 16U);
    host_expect_u32("and the machine helps itself", from_now(), NET_FROM_ITSELF);
}

static void test_own_taken(void)
{
    uint32_t tried[12];
    uint32_t count = 0;
    uint64_t at = 0;
    uint64_t tenth = 0;

    begin(RandomLeast);
    address_link(true);
    go_on(10U * SECOND);
    for (uint32_t i = 0; i < 12U; i++) {
        uint32_t own = 0;

        /* The next address the machine asks for. */
        for (uint32_t turns = 0; turns < 1200U; turns++) {
            own = get(last()->bytes + 38, 4);
            if (is_arp(last(), 0, own) && (count == 0 || own != tried[count - 1U])) {
                break;
            }
            go_on(100U * MS);
        }
        for (uint32_t before = 0; before < count; before++) {
            host_expect("each is another one", tried[before] != own);
        }
        host_expect("of its own kind", is_own(own));
        if (i == 10U) {
            tenth = clock_now;
        }
        tried[count++] = own;
        (void) arp_from(other_card, 2, own, 0);
    }
    host_expect_u32("no server is told", count_kind(0, DECLINE, &at) + 12U, taken_told);
    at = 0;
    host_expect("ten taken are enough to slow down", clock_now - tenth >= 59U * SECOND);
    host_expect("but not for ever", clock_now - tenth <= 70U * SECOND);

    address_link(false);
    address_link(true);
    clock_now += 1U;

    uint64_t back = clock_now;
    uint32_t before = sent_count;

    while (count_arp(before, 0, get(last()->bytes + 38, 4)) == 0 &&
           clock_now - back < 200U * SECOND) {
        go_on(100U * MS);
    }
    host_expect("nor longer for the servers looked for meanwhile",
                clock_now - back >= 69U * SECOND && clock_now - back <= 72U * SECOND);
}

static void test_defence(void)
{
    uint64_t at = 0;

    begin(RandomLeast);
    get_lease(&plain);
    go_on(20U * SECOND);
    changes = 0;

    uint32_t before = sent_count;

    host_expect("another's word on other addresses is the stack's",
                !arp_from(other_card, 1, IP(10, 0, 0, 9), LENT));
    host_expect("and so is this machine's own", !arp_from(machine, 1, LENT, LENT));
    host_expect("a machine that looks at the address is answered by the stack",
                !arp_from(other_card, 1, 0, LENT));
    host_expect_u32("nothing is said to those", sent_count, before);

    /* What only looks like it: another protocol, other kinds of address, other operations. */
    static const uint32_t odd[][2] = {{12, 0x0800}, {12, 0x8035}, {14, 6},
                                      {16, 0x86DD}, {18, 0x0804}, {18, 0x0610},
                                      {20, 0},      {20, 3},      {20, 8}};

    for (uint32_t i = 0; i < sizeof(odd) / sizeof(odd[0]); i++) {
        uint8_t frame[60];

        make_arp(frame, other_card, 1, LENT, LENT);
        put(frame + odd[i][0], odd[i][1], 2);
        host_expect("what is no such packet is the stack's", !arrive(frame, sizeof(frame)));
    }
    host_expect_u32("and means nothing here", sent_count, before);

    host_expect("one that has it is not", arp_from(other_card, 1, LENT, LENT));
    host_expect_u32("it is told whose it is", count_arp(before, LENT, LENT), 1);
    host_expect_u32("once", sent_count, before + 1U);
    host_expect_u32("as is this machine's user", taken_told, 1);
    host_expect_u32("the address is kept", address_now(), LENT);
    go_on(10U * SECOND);
    (void) arp_from(other_card, 2, LENT, 0);
    host_expect_u32("again after a while", count_arp(before, LENT, LENT), 2);
    host_expect_u32("and kept", address_now(), LENT);
    go_on(9U * SECOND);
    (void) arp_from(other_card, 2, LENT, 0);
    host_expect_u32("but not from one that insists", address_now(), 0);
    host_expect_u32("the server is told", count_kind(before, DECLINE, &at), 1);
    go_on(11U * SECOND);
    host_expect_u32("and asked for another", count_kind(before, DISCOVER, &at), 1);

    /* Within the two seconds in which the others are told. */
    begin(RandomLeast);
    get_lease(&plain);
    (void) arp_from(other_card, 2, LENT, 0);
    (void) arp_from(other_card, 2, LENT, 0);
    before = sent_count;
    go_on(5U * SECOND);
    host_expect_u32("an address given up is not told of any more", sent_count, before);

    /* An own one lost while a lease is looked at. */
    begin(RandomLeast);
    address_link(true);
    go_on(20U * SECOND);
    address_link(false);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);
    (void) answer(ACK, &plain);
    go_on(100U * MS);
    (void) arp_from(other_card, 2, address_now(), 0);
    (void) arp_from(other_card, 2, address_now(), 0);
    host_expect_u32("the own address is lost", address_now(), 0);
    go_on(1U * SECOND);
    host_expect_u32("and the lease goes its way", address_now(), LENT);

    /* One of the machine's own gives way to the next. */
    begin(RandomLeast);
    address_link(true);
    go_on(20U * SECOND);

    uint32_t own = address_now();

    (void) arp_from(other_card, 2, own, 0);
    (void) arp_from(other_card, 2, own, 0);
    host_expect_u32("an own address is given up as well", address_now(), 0);
    go_on(5U * SECOND);
    host_expect("for the next one", is_own(address_now()) && address_now() != own);
    host_expect_u32("which no server hears of", count_kind(0, DECLINE, &at), 0);
}

static NetConfiguration typed(uint32_t address, uint32_t prefix, uint32_t gateway)
{
    NetConfiguration out;

    memset(&out, 0, sizeof(out));
    out.address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4};
    put(out.address.bytes, address, 4);
    out.prefix = prefix;
    if (gateway != 0) {
        out.gateway = (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4};
        put(out.gateway.bytes, gateway, 4);
    }

    return out;
}

static void test_typed_in(void)
{
    NetConfiguration given = typed(IP(10, 0, 0, 77), 24, IP(10, 0, 0, 1));
    NetConfiguration in_use;
    uint64_t at = 0;

    strcpy(given.domain, "typed.example");
    begin(RandomLeast);
    get_lease(&plain);
    go_on(3U * SECOND);
    changes = 0;

    uint32_t before = sent_count;

    host_expect_u32("an address can be typed in", address_configure(NET_FROM_FIXED, &given), 0);
    host_expect_u32("in the place of another", address_now(), 0);
    go_on(499U * MS);
    host_expect_u32("the others are asked for it", count_arp(before, 0, IP(10, 0, 0, 77)), 2);
    go_on(1U * MS);
    host_expect_u32("before it is used", address_in_use(&in_use), NET_FROM_FIXED);
    host_expect("as it was typed", memcmp(&in_use, &given, sizeof(given)) == 0);
    host_expect_string("with its domain", in_use.domain, "typed.example");
    go_on(4000U * SECOND);
    host_expect_u32("no server is asked any more",
                    count_kind(before, REQUEST, &at) + count_kind(before, DISCOVER, &at), 0);
    host_expect("an answer of one is nothing to it", !answer(ACK, &plain));

    before = sent_count;
    address_link(false);
    address_link(true);
    go_on(3U * SECOND);
    host_expect_u32("it is told of again with the cable back",
                    count_arp(before, IP(10, 0, 0, 77), IP(10, 0, 0, 77)), 2);
    host_expect_u32("and stays", from_now(), NET_FROM_FIXED);

    before = sent_count;
    for (uint32_t i = 0; i < 100U; i++) {
        (void) arp_from(other_card, 2, IP(10, 0, 0, 77), 0);
        go_on(100U * MS);
    }
    host_expect_u32("it stays whoever insists", from_now(), NET_FROM_FIXED);
    host_expect_u32("who hears of it now and then", sent_count, before + 1U);

    host_expect_u32("a lease can be asked for again",
                    address_configure(NET_FROM_LEASE, &nothing_typed), 0);
    host_expect_u32("in the place of that", address_now(), 0);
    go_on(0);
    host_expect_u32("from any server", kind_of(last()), DISCOVER);
    host_expect_u32("where there was one before", option_number(last(), 50), LENT);

    /* Another machine has it. */
    begin(RandomLeast);
    address_link(true);
    (void) address_configure(NET_FROM_FIXED, &given);
    go_on(100U * MS);
    changes = 0;
    host_expect("one typed in may be free", !address_was_taken());
    (void) arp_from(other_card, 2, IP(10, 0, 0, 77), 0);
    host_expect("or another's", address_was_taken());
    host_expect_u32("which is told", changes, 1);
    before = sent_count;
    go_on(1000U * SECOND);
    host_expect_u32("then there is none", address_now(), 0);
    host_expect_u32("and nothing more is tried", sent_count, before);
    address_link(false);
    address_link(true);
    host_expect("until the cable leads elsewhere", !address_was_taken());
    go_on(1U * SECOND);
    host_expect_u32("where it may be free", from_now(), NET_FROM_FIXED);

    begin(RandomLeast);
    get_lease(&plain);
    go_on(5U * SECOND);
    changes = 0;
    host_expect_u32("a lease there is can be asked for",
                    address_configure(NET_FROM_LEASE, &nothing_typed), 0);
    go_on(0);
    host_expect_u32("which renews it", kind_of(last()), REQUEST);
    (void) answer(ACK, &plain);
    go_on(1U * SECOND);
    host_expect_u32("and changes nothing", changes, 0);

    begin(RandomLeast);
    (void) address_configure(NET_FROM_FIXED, &given);
    go_on(5U * SECOND);
    host_expect_u32("without a link it waits", address_now() + sent_count, 0);
    address_link(true);
    go_on(1U * SECOND);
    host_expect_u32("for one", address_now(), IP(10, 0, 0, 77));

    (void) address_configure(NET_FROM_NOWHERE, NULL);
    before = sent_count;
    go_on(100U * SECOND);
    host_expect_u32("none is wanted either", address_now(), 0);
    host_expect_u32("and that is quiet", sent_count, before);
    host_expect("the stack sees all there is", !answer(OFFER, &plain));
}

/* A lease that is not wanted any more goes back to its server, by the way its answer came. */
static void test_given_back(void)
{
    NetConfiguration given = typed(IP(10, 0, 0, 77), 24, IP(10, 0, 0, 1));
    const Sent *release;
    uint64_t at = 0;

    begin(RandomLeast);
    get_lease(&plain);
    go_on(5U * SECOND);

    uint32_t before = sent_count;

    host_expect_u32("no address may be wanted", address_configure(NET_FROM_NOWHERE, NULL), 0);
    host_expect_u32("the lease goes back at once", sent_count, before + 1U);
    release = last();
    host_expect_u32("with a word to its server", kind_of(release), RELEASE);
    host_expect("alone", memcmp(release->bytes, server_card, 6) == 0 &&
                             get(release->bytes + 30, 4) == SERVER);
    host_expect("from the address it is about", get(release->bytes + 26, 4) == LENT &&
                                                    get(release->bytes + MESSAGE + 12U, 4) == LENT);
    host_expect_u32("which names the server", option_number(release, 54), SERVER);
    host_expect("and wants nothing", !has_option(release, 50) && !has_option(release, 55));
    host_expect("in a whole message", sums_right(release->bytes));
    host_expect_u32("there is no address then", address_now(), 0);
    go_on(1000U * SECOND);
    host_expect_u32("nor is one asked for", sent_count, before + 1U);

    host_expect_u32("until one is wanted again", address_configure(NET_FROM_LEASE, &nothing_typed),
                    0);
    go_on(0);
    host_expect_u32("from any server", kind_of(last()), DISCOVER);
    host_expect_u32("if it can be, the same", option_number(last(), 50), LENT);

    begin(RandomLeast);
    get_lease(&plain);
    before = sent_count;
    (void) address_configure(NET_FROM_FIXED, &given);
    host_expect_u32("one typed in sends the lease back too", count_kind(before, RELEASE, &at), 1);
    before = sent_count;
    (void) address_configure(NET_FROM_NOWHERE, NULL);
    go_on(SECOND);
    host_expect_u32("and is nobody's to have back", sent_count, before);

    begin(RandomLeast);
    get_lease(&plain);
    address_link(false);
    before = sent_count;
    (void) address_configure(NET_FROM_NOWHERE, NULL);
    host_expect_u32("without a link nobody would hear it", sent_count, before);
    host_expect_u32("and the address goes all the same", address_now(), 0);
}

static void expect_terms(uint32_t lender, uint32_t past, uint32_t left)
{
    NetAddress by;
    uint32_t for_seconds;
    uint32_t left_seconds;

    address_lent(&by, &for_seconds, &left_seconds);
    host_expect_u32("who lent it", number_of(&by), lender);
    host_expect_u32("since when", for_seconds, past);
    host_expect_u32("and until when", left_seconds, left);
}

static void test_terms(void)
{
    NetConfiguration given = typed(IP(10, 0, 0, 77), 24, IP(10, 0, 0, 1));
    Said for_ever = plain;

    begin(RandomLeast);
    expect_terms(0, 0, 0);
    host_expect("nobody is asked without a link", !address_asking());
    address_link(true);
    host_expect("somebody is with one", address_asking());
    get_lease(&plain);
    host_expect("nobody once there is one", !address_asking());
    /* The others were asked for half a second meanwhile. */
    go_on(500U * MS);
    expect_terms(SERVER, 1, 3599);
    go_on(1000U * SECOND - 1U);
    expect_terms(SERVER, 1000, 2599);
    go_on(1);
    expect_terms(SERVER, 1001, 2599);

    (void) address_configure(NET_FROM_LEASE, &nothing_typed);
    host_expect("more time is asked for", address_asking() && address_now() == LENT);
    go_on(0);
    (void) answer(ACK, &plain);
    host_expect("and the others for the address", address_asking());
    go_on(500U * MS);
    host_expect("until it is there", !address_asking());
    expect_terms(SERVER, 0, 3599);

    for_ever.lease = 0xFFFFFFFFU;
    begin(RandomLeast);
    get_lease(&for_ever);
    go_on(100000U * SECOND);
    expect_terms(SERVER, 100000, NET_LENT_FOR_EVER);

    (void) address_configure(NET_FROM_FIXED, &given);
    host_expect("one typed in is asked for", address_asking());
    go_on(SECOND);
    host_expect("for a moment", !address_asking() && address_now() == IP(10, 0, 0, 77));
    expect_terms(0, 0, 0);
}

/* What goes before the word of the server that lends the address. */
static void test_company(void)
{
    NetConfiguration company = typed(0, 0, IP(10, 0, 0, 9));
    NetConfiguration in_use;
    Said said = plain;

    said.domain = "server.example";
    said.domain_length = 14;
    company.address.family = 0;
    company.name_servers[0] =
        (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {10, 0, 0, 53}};
    strcpy(company.domain, "typed.example");

    begin(RandomLeast);
    get_lease(&said);
    changes = 0;
    host_expect_u32("a lease can have company", address_configure(NET_FROM_LEASE, &company), 0);
    host_expect_u32("which is told at once", changes, 1);
    (void) address_in_use(&in_use);
    host_expect_u32("the address is the server's", number_of(&in_use.address), LENT);
    host_expect_u32("the gateway is not", number_of(&in_use.gateway), IP(10, 0, 0, 9));
    host_expect_u32("nor who knows names", number_of(&in_use.name_servers[0]), IP(10, 0, 0, 53));
    host_expect_u32("none of the server's beside it", number_of(&in_use.name_servers[1]), 0);
    host_expect_string("nor the domain", in_use.domain, "typed.example");
    go_on(0);
    (void) answer(ACK, &said);
    go_on(SECOND);
    (void) address_in_use(&in_use);
    host_expect_u32("a new answer changes none of it", number_of(&in_use.gateway), IP(10, 0, 0, 9));
    host_expect_u32("nor tells any", changes, 1);

    /* The same address on another network, where the gateway typed in is not. */
    said.address = IP(10, 7, 0, 50);
    said.gateway = IP(10, 7, 0, 1);
    begin(RandomLeast);
    address_link(true);
    (void) address_configure(NET_FROM_LEASE, &company);
    get_lease(&said);
    (void) address_in_use(&in_use);
    host_expect_u32("a gateway elsewhere is no way out", number_of(&in_use.gateway),
                    IP(10, 7, 0, 1));
    host_expect_string("the rest stays", in_use.domain, "typed.example");

    changes = 0;
    (void) address_configure(NET_FROM_LEASE, &nothing_typed);
    (void) address_in_use(&in_use);
    host_expect("without company the server's word is all",
                changes == 1 && number_of(&in_use.name_servers[0]) == IP(10, 0, 0, 2));
    host_expect_string("of its domain too", in_use.domain, "server.example");

    company.gateway.length = 16;
    host_expect_u32("a gateway of another length is none",
                    address_configure(NET_FROM_LEASE, &company), NET_ERROR_INVALID);
    (void) address_in_use(&in_use);
    host_expect_string("and nothing of it is taken", in_use.domain, "server.example");
}

static void test_typed_wrong(void)
{
    NetConfiguration good = typed(IP(10, 0, 0, 77), 24, 0);

    begin(RandomLeast);
    get_lease(&plain);
    host_expect_u32("one with no way out will do", address_configure(NET_FROM_FIXED, &good), 0);
    (void) address_configure(NET_FROM_LEASE, &nothing_typed);
    get_lease(&plain);

    static const uint32_t bad[][3] = {
        {IP(10, 0, 0, 0), 24, 0},
        {IP(10, 0, 0, 255), 24, 0},
        {0, 24, 0},
        {IP(127, 0, 0, 1), 24, 0},
        {IP(224, 0, 0, 5), 24, 0},
        {IP(255, 255, 255, 255), 32, 0},
        {IP(10, 0, 0, 77), 0, 0},
        {IP(10, 0, 0, 77), 33, 0},
        {IP(10, 0, 0, 77), 24, IP(10, 0, 1, 1)},
        {IP(10, 0, 0, 77), 24, IP(10, 0, 0, 77)},
        {IP(10, 0, 0, 77), 24, IP(10, 0, 0, 255)},
    };

    for (uint32_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        NetConfiguration wrong = typed(bad[i][0], bad[i][1], bad[i][2]);

        host_expect_u32("what is no machine's address is refused",
                        address_configure(NET_FROM_FIXED, &wrong), NET_ERROR_INVALID);
    }

    NetConfiguration longer = good;

    longer.address.family = NET_FAMILY_IPV6;
    longer.address.length = 16;
    host_expect_u32("so is one of another family", address_configure(NET_FROM_FIXED, &longer),
                    NET_ERROR_INVALID);
    longer = good;
    longer.name_servers[2] = (NetAddress) {.family = NET_FAMILY_IPV6, .length = 16, .bytes = {1}};
    host_expect_u32("or a name server of one", address_configure(NET_FROM_FIXED, &longer),
                    NET_ERROR_INVALID);
    longer = good;
    longer.address.length = 16;
    host_expect_u32("or of another length", address_configure(NET_FROM_FIXED, &longer),
                    NET_ERROR_INVALID);
    longer = good;
    longer.address.family = 0;
    host_expect_u32("or none", address_configure(NET_FROM_FIXED, &longer), NET_ERROR_INVALID);
    host_expect_u32("an own one cannot be asked for", address_configure(NET_FROM_ITSELF, &good),
                    NET_ERROR_NOT_SUPPORTED);
    host_expect_u32("nor anything unknown", address_configure(77, &good), NET_ERROR_NOT_SUPPORTED);
    host_expect_u32("and what there was is there still", address_now(), LENT);
}

/* Whether one is to come: whoever needs the network waits for it as long as that is so. */
static void test_sought(void)
{
    NetConfiguration given = typed(IP(10, 0, 0, 77), 24, IP(10, 0, 0, 1));

    begin(RandomLeast);
    host_expect("no address is to come without a link", !address_sought());
    address_link(true);
    host_expect("one is with it", address_sought());
    go_on(12U * SECOND);
    host_expect("also while nobody answers", address_sought() && address_now() == 0);
    address_link(false);
    host_expect("not with the cable out again", !address_sought());
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);
    host_expect("while a server is asked for what it offers", address_sought());
    (void) answer(ACK, &plain);
    go_on(0);
    host_expect("and the others for what it gave", address_sought() && address_now() == 0);

    begin(RandomLeast);
    address_link(true);
    (void) address_configure(NET_FROM_FIXED, &given);
    host_expect("one typed in is to come", address_sought());
    (void) arp_from(other_card, 2, IP(10, 0, 0, 77), 0);
    host_expect("but not one that is another's", !address_sought());
    (void) address_configure(NET_FROM_LEASE, &nothing_typed);
    host_expect("a lease is", address_sought());
    (void) address_configure(NET_FROM_NOWHERE, NULL);
    host_expect("and nothing when none is wanted", !address_sought());
}

/* What a server may say about the network, and what is made of it. */
static void test_odd_networks(void)
{
    static const struct
    {
        uint32_t address;
        uint32_t mask;
        uint32_t gateway;
        uint32_t prefix;
        uint32_t way_out;
    } cases[] = {
        {IP(10, 1, 2, 3), 0, IP(10, 9, 9, 9), 8, IP(10, 9, 9, 9)},
        {IP(172, 16, 2, 3), 0, 0, 16, 0},
        {IP(192, 168, 2, 3), 0, IP(192, 168, 2, 1), 24, IP(192, 168, 2, 1)},
        {IP(192, 168, 2, 3), IP(255, 0, 255, 0), 0, 24, 0},
        {IP(10, 1, 2, 2), IP(255, 255, 255, 252), IP(10, 1, 2, 1), 30, IP(10, 1, 2, 1)},
        {IP(10, 1, 2, 3), IP(255, 255, 255, 255), IP(10, 1, 2, 1), 32, 0},
        {IP(10, 1, 2, 3), IP(255, 255, 0, 0), IP(10, 2, 0, 1), 16, 0},
        {IP(10, 1, 2, 3), IP(255, 255, 0, 0), IP(10, 1, 2, 3), 16, 0},
        {IP(10, 1, 2, 3), IP(255, 255, 0, 0), IP(10, 1, 255, 255), 16, 0},
        {IP(100, 64, 0, 2), IP(255, 192, 0, 0), IP(100, 127, 0, 1), 10, IP(100, 127, 0, 1)},
    };

    for (uint32_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        Said said = plain;
        NetConfiguration in_use;

        said.address = cases[i].address;
        said.mask = cases[i].mask;
        said.gateway = cases[i].gateway;
        begin(RandomVaries);
        get_lease(&said);
        (void) address_in_use(&in_use);
        host_expect_u32("the address", number_of(&in_use.address), cases[i].address);
        host_expect_u32("its network, by its class if need be", in_use.prefix, cases[i].prefix);
        host_expect_u32("and a way out only where there is one", number_of(&in_use.gateway),
                        cases[i].way_out);
    }

    Said said = plain;
    NetConfiguration in_use;

    said.names[0] = IP(127, 0, 0, 1);
    said.names[1] = IP(10, 0, 0, 2);
    said.names[2] = IP(10, 0, 0, 3);
    said.names[3] = IP(10, 0, 0, 4);
    begin(RandomVaries);
    get_lease(&said);
    (void) address_in_use(&in_use);
    host_expect_u32("a name server that is none is passed over", number_of(&in_use.name_servers[0]),
                    IP(10, 0, 0, 2));
    host_expect_u32("of the first three", number_of(&in_use.name_servers[1]), IP(10, 0, 0, 3));
    host_expect_u32("for there is room for no more", in_use.name_servers[2].family, 0);
    host_expect_string("a network need not have a domain", in_use.domain, "");

    static char longest[256];
    static const struct
    {
        const char *said;
        uint32_t length;
        const char *is;
    } domains[] = {
        {"lan", 3, "lan"},
        {"Some_Where-1.example", 20, "Some_Where-1.example"},
        {"lan\0", 4, "lan"},
        {"fritz.box.", 10, "fritz.box"},
        {"one.example two.example", 23, "one.example"},
        {"evil\x1B[2J", 8, "evil"},
        {".lan", 4, ""},
        {"...", 3, ""},
        {"", 0, ""},
        {longest, 255, longest},
    };

    memset(longest, 'a', 255);
    for (uint32_t i = 0; i < sizeof(domains) / sizeof(domains[0]); i++) {
        said.domain = domains[i].said;
        said.domain_length = domains[i].length;
        begin(RandomVaries);
        get_lease(&said);
        (void) address_in_use(&in_use);
        host_expect_string("of its domain what can be one is taken", in_use.domain, domains[i].is);
    }

    static const uint32_t nobodys[] = {0,
                                       IP(127, 0, 0, 5),
                                       IP(224, 0, 0, 1),
                                       IP(240, 0, 0, 1),
                                       IP(255, 255, 255, 255),
                                       IP(10, 0, 0, 0),
                                       IP(10, 0, 0, 255)};

    for (uint32_t i = 0; i < sizeof(nobodys) / sizeof(nobodys[0]); i++) {
        said = plain;
        said.address = nobodys[i];
        begin(RandomVaries);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &said);
        go_on(1U * SECOND);
        host_expect_u32("an address that is no machine's is not asked for", sent_count, 1);
        (void) answer(OFFER, &plain);
        go_on(0);
        host_expect_u32("a better one is", kind_of(last()), REQUEST);
        (void) answer(ACK, &said);
        go_on(1U * SECOND);
        host_expect_u32("nor is it taken", address_now() + count_arp(0, 0, said.address), 0);
    }

    said = plain;
    said.server = 0;
    begin(RandomVaries);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &said);
    go_on(1U * SECOND);
    host_expect_u32("nor one that nobody offers", sent_count, 1);
}

/* Changed in one place, and sealed again unless the damage is to show there. */
typedef struct
{
    const char *what;
    uint32_t at;
    uint32_t bytes;
    uint32_t value;
    bool sealed;
    bool for_the_stack;
} Damage;

static void test_damaged(void)
{
    static const Damage damages[] = {
        {"another protocol", 12, 2, 0x86DD, true, true},
        {"another version", 14, 1, 0x65, true, true},
        {"a header too short", 14, 1, 0x44, true, true},
        {"a header longer than all", 14, 1, 0x4F, true, true},
        {"no datagram", 23, 1, 6, true, true},
        {"another port", UDP + 2U, 2, 69, true, true},
        {"a later piece", 20, 2, 0x0010, true, true},
        {"a first piece", 20, 2, 0x2000, true, false},
        {"more than came", 16, 2, 600, true, false},
        {"less than its header", 16, 2, 19, true, false},
        {"a datagram longer than its packet", UDP + 4U, 2, 500, true, false},
        {"one too short for a message", UDP + 4U, 2, 200, true, false},
        {"a wrong header", 25, 1, 0x55, false, false},
        {"a wrong datagram", UDP + 7U, 1, 0x55, false, false},
        {"a question", MESSAGE, 1, 1, true, false},
        {"another kind of card", MESSAGE + 1U, 1, 6, true, false},
        {"a longer card address", MESSAGE + 2U, 1, 8, true, false},
        {"another's card", MESSAGE + 33U, 1, 0x77, true, false},
        {"another conversation", MESSAGE + 4U, 4, 0x11223344, true, false},
        {"no mark", MESSAGE + 239U, 1, 0x64, true, false},
        {"no kind of message", OPTIONS, 1, 77, true, false},
        {"an unknown kind", OPTIONS + 2U, 1, 9, true, false},
        {"none", OPTIONS + 2U, 1, 0, true, false},
        {"a question's kind", OPTIONS + 2U, 1, REQUEST, true, false},
        {"an option past the end", OPTIONS + 4U, 1, 200, true, false},
    };
    uint8_t frame[FRAME_ROOM];

    for (uint32_t i = 0; i < sizeof(damages) / sizeof(damages[0]); i++) {
        const Damage *damage = &damages[i];

        begin(RandomVaries);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &plain);
        go_on(0);

        uint32_t length = make(frame, ACK, &plain);

        put(frame + damage->at, damage->value, damage->bytes);
        if (damage->sealed) {
            /* Sealed by the lengths it should have, whatever it says of them now. */
            uint8_t said[4];

            memcpy(said, frame + 16, 2);
            memcpy(said + 2, frame + UDP + 4U, 2);
            put(frame + 24, 0, 2);
            put(frame + 24, ~sum_of(0, frame + 14, 20) & 0xFFFF, 2);
            put(frame + UDP + 6U, 0, 2);
        }

        bool taken_here = arrive(frame, length);

        go_on(1U * SECOND);
        if (address_now() != 0 || taken_here == damage->for_the_stack) {
            printf("damage: %s\n", damage->what);
        }
        host_expect_u32("a damaged answer gives no address", address_now(), 0);
        host_expect("and goes to whom it is for", taken_here != damage->for_the_stack);
        (void) answer(ACK, &plain);
        go_on(1U * SECOND);
        host_expect_u32("the next, whole one does", address_now(), LENT);
    }

    /* Cut short, at every length there is. */
    begin(RandomVaries);
    address_link(true);
    go_on(0);
    (void) answer(OFFER, &plain);
    go_on(0);

    uint32_t length = make(frame, ACK, &plain);

    for (uint32_t cut = 0; cut < length; cut++) {
        (void) arrive(frame, cut);
    }
    go_on(1U * SECOND);
    host_expect_u32("one cut short gives none either", address_now(), 0);
    /* Said to be as long as it is, so that the options alone are cut. */
    for (uint32_t cut = OPTIONS; cut < length - 1U; cut++) {
        uint8_t shorter[FRAME_ROOM];

        begin(RandomVaries);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &plain);
        go_on(0);
        (void) make(shorter, ACK, &plain);
        (void) arrive(shorter, finish(shorter, cut));
        go_on(1U * SECOND);
        host_expect("half an answer is whole or nothing",
                    address_now() == 0 || address_now() == LENT);
    }
}

/* What is right, though it does not look like what most servers send. */
static void test_unusual(void)
{
    uint8_t frame[FRAME_ROOM];
    uint32_t length;

    begin(RandomVaries);
    address_link(true);
    go_on(0);

    /* A datagram without a checksum. */
    length = make(frame, OFFER, &plain);
    put(frame + UDP + 6U, 0, 2);
    (void) arrive(frame, length);
    go_on(0);
    host_expect_u32("a checksum may be left out", kind_of(last()), REQUEST);

    /* Padding before and between the options, and an option nobody asked for. */
    length = make(frame, ACK, &plain);
    memmove(frame + OPTIONS + 7U, frame + OPTIONS, length - OPTIONS);
    memcpy(frame + OPTIONS, "\0\0\x0C\x02hi\0", 7);
    (void) arrive(frame, finish(frame, length + 7U));
    go_on(1U * SECOND);
    host_expect_u32("there may be more in it than is needed", address_now(), LENT);

    /* Options that found no room among the others. */
    for (uint32_t which = 1; which <= 3U; which++) {
        uint32_t at = OPTIONS;
        uint32_t file = MESSAGE + 108U;
        uint32_t name = MESSAGE + 44U;
        NetConfiguration in_use;

        begin(RandomVaries);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &plain);
        go_on(0);
        (void) make(frame, ACK, &plain);
        memset(frame + OPTIONS, 0, FRAME_ROOM - OPTIONS);
        memcpy(frame + at, "\x34\x01", 2);
        frame[at + 2U] = (uint8_t) which;
        at += 3U;
        at = put_option(frame, at, 54, &plain.server, 1);
        frame[at++] = 255;
        memcpy(frame + file, "\x35\x01\x05\x01\x04\xFF\xFF\x00\x00\xFF", 10);
        memcpy(frame + name, "\x03\x04\x0A\x00\x07\x01\xFF", 7);
        (void) arrive(frame, finish(frame, at));
        go_on(1U * SECOND);
        (void) address_in_use(&in_use);
        host_expect_u32("options may be where the file's name was", number_of(&in_use.address),
                        (which & 1U) != 0 ? LENT : 0);
        host_expect_u32("all of them", in_use.prefix, (which & 1U) != 0 ? 16 : 0);
        host_expect_u32("and where the server's was", number_of(&in_use.gateway),
                        which == 3U ? IP(10, 0, 7, 1) : 0);
    }

    /* Options of the wrong size count for nothing, and what follows them does. */
    static const struct
    {
        const char *options;
        uint32_t length;
        uint32_t prefix;
        uint32_t name;
    } sizes[] = {
        {"\x35\x01\x05\x01\x02\xFF\xFF\x00\x00\x06\x04\x0A\x00\x00\x02\xFF", 16, 8,
         IP(10, 0, 0, 2)},
        {"\x35\x01\x05\x01\x00\x06\x03\x0A\x00\x00\xFF", 11, 8, 0},
        {"\x35\x01\x05\x01\x04\xFF\xFF\x00\x00\x06\x06\x0A\x00\x00\x02\x0A\x00\xFF", 18, 16,
         IP(10, 0, 0, 2)},
        {"\x35\x01\x05\x34\x00\x01\x04\xFF\xFF\x00\x00\xFF", 12, 16, 0},
        /* A kind of no size, before what would be one. */
        {"\x35\x00\x05\x01\x00\xFF", 6, 0, 0},
        /* The last one's size is where the message ends. */
        {"\x35\x01\x05\x01", 4, 0, 0},
    };

    for (uint32_t i = 0; i < sizeof(sizes) / sizeof(sizes[0]); i++) {
        NetConfiguration in_use;

        begin(RandomVaries);
        address_link(true);
        go_on(0);
        (void) answer(OFFER, &plain);
        go_on(0);
        (void) make(frame, ACK, &plain);
        memset(frame + OPTIONS, 0, FRAME_ROOM - OPTIONS);
        memcpy(frame + OPTIONS, "\x36\x04\x0A\x00\x00\x01", 6);
        memcpy(frame + OPTIONS + 6U, sizes[i].options, sizes[i].length);
        /* An option past its end, for whoever looks where nobody said there were any. */
        memcpy(frame + MESSAGE + 108U, "\x01\xFF", 2);
        (void) arrive(frame, finish(frame, OPTIONS + 6U + sizes[i].length));
        go_on(1U * SECOND);
        (void) address_in_use(&in_use);
        host_expect_u32("an option of the wrong size is none", in_use.prefix, sizes[i].prefix);
        host_expect_u32("nor half of one", number_of(&in_use.name_servers[0]), sizes[i].name);
        host_expect_u32("whatever follows", in_use.name_servers[1].family, 0);
    }

    /* A header with options of its own. */
    begin(RandomVaries);
    address_link(true);
    go_on(0);
    length = make(frame, OFFER, &plain);
    memmove(frame + 38, frame + 34, length - 34U);
    memset(frame + 34, 1, 4);
    frame[14] = 0x46;
    put(frame + 16, length + 4U - 14U, 2);
    put(frame + 24, 0, 2);
    put(frame + 24, ~sum_of(0, frame + 14, 24) & 0xFFFF, 2);
    (void) arrive(frame, length + 4U);
    go_on(0);
    host_expect_u32("a header may have options of its own", kind_of(last()), REQUEST);

    /* One that says so and is not there, in a frame as short as can be. */
    memset(frame + 34, 0, FRAME_ROOM - 34U);
    frame[14] = 0x4F;
    host_expect("a header past the frame's end is the stack's", !arrive(frame, 42));
    /* One too short to be a header, though a port seems to follow it. */
    Said there = plain;

    there.address = IP(10, 0, 0, 68);
    length = make(frame, OFFER, &there);
    frame[14] = 0x44;
    host_expect("and so is one too short", !arrive(frame, length));
    DhcpAnswer read;

    host_expect("neither is read as a message", !dhcp_read(frame, length, machine, &read));

    /* The frame's own padding is no part of it. */
    begin(RandomVaries);
    address_link(true);
    go_on(0);
    length = make(frame, OFFER, &plain);
    (void) arrive(frame, length + 30U);
    go_on(0);
    host_expect_u32("a frame may be longer than what is in it", kind_of(last()), REQUEST);

    /* An offer that comes when none is looked for. */
    get_lease(&plain);
    uint32_t before = sent_count;
    host_expect("a late offer is nobody's", answer(OFFER, &plain));
    (void) answer(ACK, &plain);
    (void) answer(NAK, &plain);
    go_on(1U * SECOND);
    host_expect("and changes nothing", sent_count <= before + 1U && address_now() == LENT);
}

/* Anything at all, for a long time: no harm is done, and no more is sent than is due. */
static void test_noise(void)
{
    uint8_t frame[FRAME_ROOM];
    uint32_t held = 0;

    begin(RandomVaries);
    address_link(true);
    go_on(0);
    for (uint32_t i = 0; i < 60000U; i++) {
        uint32_t what = next_random() % 16U;
        uint32_t kind = kind_of(last());

        if (what < 6U && kind != 0) {
            (void) answer(kind == DISCOVER ? OFFER : ACK, &plain);
        } else if (what < 12U) {
            uint32_t length = make(frame, 1U + next_random() % 7U, &plain);

            for (uint32_t change = next_random() % 6U; change != 0; change--) {
                frame[next_random() % length] = (uint8_t) next_random();
            }
            if (next_random() % 4U != 0 && get(frame + UDP + 4U, 2) <= FRAME_ROOM - UDP) {
                seal(frame);
            }
            (void) arrive(frame, next_random() % 8U == 0 ? next_random() % length : length);
        } else if (what < 14U) {
            const uint8_t *card = next_random() % 8U == 0 ? machine : other_card;
            uint32_t about = next_random() % 2U == 0 ? address_now() : get(last()->bytes + 38, 4);

            (void) arp_from(card, 1U + next_random() % 2U, next_random() % 3U == 0 ? 0 : about,
                            about);
        } else if (what == 14U) {
            address_link(next_random() % 8U != 0);
        } else {
            for (uint32_t at = 0; at < 200U; at++) {
                frame[at] = (uint8_t) next_random();
            }
            (void) arrive(frame, next_random() % 200U);
        }
        go_on(next_random() % 3000U * MS);

        NetConfiguration in_use;
        uint32_t from = address_in_use(&in_use);
        uint32_t first = number_of(&in_use.address) >> 24;

        if ((from == NET_FROM_NOWHERE) != (first == 0) || first == 127U || first >= 224U ||
            from == NET_FROM_FIXED || in_use.prefix > 32U) {
            host_expect("only an address that makes sense is ever used", false);
            break;
        }
        held += from != NET_FROM_NOWHERE;
    }
    host_expect("there is one much of the time all the same", held > 10000U);
    /* 25 hours of it, with some 40,000 frames that mean something. */
    host_expect("nothing is answered more than it asks", sent_count < 120000U);
}

void test_tcpip_address(void)
{
    test_first_lease();
    test_silence();
    test_no_word_after_offer();
    test_out_of_turn();
    test_renewal();
    test_expiry();
    test_server_times();
    test_refusal();
    test_cable();
    test_own_address();
    test_taken_before();
    test_own_taken();
    test_defence();
    test_typed_in();
    test_given_back();
    test_terms();
    test_company();
    test_typed_wrong();
    test_sought();
    test_odd_networks();
    test_damaged();
    test_unusual();
    test_noise();
}
