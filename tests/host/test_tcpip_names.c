/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Names looked up (components/tcpip/lookup.c, over NetBSD's parser of
 * messages, ADR-701). The name servers are played here: they answer, refuse,
 * are silent, or say what nobody asked; and others answer in their place. The
 * messages are written here from RFC 1035's own layouts.
 */

#include "host_test.h"
#include "lookup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SECOND 1000000000ULL
#define NUMBER 0xBEEFU

#define TYPE_A 1U
#define TYPE_CNAME 5U
#define TYPE_PTR 12U
#define TYPE_AAAA 28U
#define CLASS_IN 1U
#define CLASS_CHAOS 3U

/* The head's flags: an answer, by a server that asks others. */
#define ANSWER 0x8180U
#define CUT 0x0200U
#define FORMAT_ERROR 1U
#define SERVER_FAILED 2U
#define NO_SUCH_NAME 3U
#define REFUSED 5U

#define FIRST_SERVER {.family = NET_FAMILY_IPV4, .length = 4, .port = 53, .bytes = {10, 0, 0, 2}}
#define SECOND_SERVER {.family = NET_FAMILY_IPV4, .length = 4, .port = 53, .bytes = {10, 0, 0, 3}}
#define THIRD_SERVER {.family = NET_FAMILY_IPV4, .length = 4, .port = 53, .bytes = {10, 0, 0, 4}}

static const NetAddress servers[] = {FIRST_SERVER, SECOND_SERVER, THIRD_SERVER};

typedef struct
{
    uint8_t bytes[2000];
    uint32_t length;
} Message;

static Lookup lookup;
static uint64_t clock_now;

static NetConfiguration network_of(uint32_t count, const char *domain)
{
    NetConfiguration network;

    memset(&network, 0, sizeof(network));
    for (uint32_t i = 0; i < count; i++) {
        network.name_servers[i] = servers[i];
        network.name_servers[i].port = 0;
    }
    strcpy(network.domain, domain);

    return network;
}

static uint32_t begin_with(const char *name, uint32_t count, const char *domain)
{
    NetConfiguration network = network_of(count, domain);

    memset(&lookup, 0xEE, sizeof(lookup));
    clock_now = 100U * SECOND;

    return lookup_begin_name(&lookup, name, (uint32_t) strlen(name), &network, NUMBER);
}

static void begin(const char *name, uint32_t count)
{
    host_expect_u32("a name can be asked for", begin_with(name, count, ""), 0);
}

static void put_8(Message *message, uint32_t value)
{
    message->bytes[message->length++] = (uint8_t) value;
}

static void put_16(Message *message, uint32_t value)
{
    put_8(message, value >> 8);
    put_8(message, value);
}

/* A name's text as labels; a '>' and a number at its end is a pointer to that place. */
static void put_name(Message *message, const char *name)
{
    while (*name != '\0' && *name != '>') {
        uint32_t size = (uint32_t) strcspn(name, ".>");

        put_8(message, size);
        for (uint32_t i = 0; i < size; i++) {
            put_8(message, (uint8_t) name[i]);
        }
        name += size;
        name += *name == '.';
    }
    if (*name == '>') {
        put_16(message, 0xC000U | (uint32_t) atoi(name + 1));
    } else {
        put_8(message, 0);
    }
}

static void put_head(Message *message, uint32_t flags, uint32_t answers)
{
    message->length = 0;
    put_16(message, NUMBER);
    put_16(message, flags);
    put_16(message, 1);
    put_16(message, answers);
    put_16(message, 0);
    put_16(message, 0);
}

static void put_question(Message *message, const char *name, uint32_t type, uint32_t class)
{
    put_name(message, name);
    put_16(message, type);
    put_16(message, class);
}

/* A record's own part, before what it holds. */
static void put_record(Message *message, const char *name, uint32_t type, uint32_t class,
                       uint32_t size)
{
    put_question(message, name, type, class);
    put_16(message, 0);
    put_16(message, 300);
    put_16(message, size);
}

static void put_address(Message *message, const char *name, uint32_t last)
{
    put_record(message, name, TYPE_A, CLASS_IN, 4);
    put_8(message, 192);
    put_8(message, 0);
    put_8(message, 2);
    put_8(message, last);
}

static void put_link(Message *message, const char *name, uint32_t type, const char *target)
{
    put_record(message, name, type, CLASS_IN, 0);

    uint32_t at = message->length;

    put_name(message, target);
    message->bytes[at - 1U] = (uint8_t) (message->length - at);
}

/* As it comes: of just its own length, so that a look past it can be caught. */
static void give(const Message *message, const NetAddress *from)
{
    uint8_t *alone = malloc(message->length != 0 ? message->length : 1U);

    memcpy(alone, message->bytes, message->length);
    lookup_answer(&lookup, from, alone, message->length, clock_now);
    free(alone);
}

static bool found_last(uint32_t place, uint32_t last)
{
    static const uint8_t before[] = {192, 0, 2};
    const NetAddress *address = &lookup.found.addresses[place];

    return address->family == NET_FAMILY_IPV4 && address->length == 4 && address->port == 0 &&
           memcmp(address->bytes, before, 3) == 0 && address->bytes[3] == last;
}

static void test_question(void)
{
    static const uint8_t wanted[] = {0xBE, 0xEF, 0x01, 0x00, 0,   1,   0,   0, 0,   0,
                                     0,    0,    4,    'i',  'n', 'f', 'o', 4, 'c', 'e',
                                     'r',  'n',  2,    'c',  'h', 0,   0,   1, 0,   1};
    NetAddress to;

    begin("info.cern.ch", 1);
    host_expect_u32("the message has its length", lookup.message_length, sizeof(wanted));
    host_expect("and says what is asked", memcmp(lookup.message, wanted, sizeof(wanted)) == 0);
    host_expect("it is to be sent at once", lookup_due(&lookup) <= clock_now);
    host_expect("which it is", lookup_ask(&lookup, clock_now, &to));
    host_expect("to the server, at the port for names", memcmp(&to, &servers[0], sizeof(to)) == 0);
    host_expect("not twice", !lookup_ask(&lookup, clock_now, &to));
}

/* The name asked for, as text. */
static const char *asked_name(void)
{
    static char text[300];
    uint32_t length = 0;

    for (uint32_t at = 12; lookup.message[at] != 0; at += lookup.message[at] + 1U) {
        memcpy(text + length, lookup.message + at + 1U, lookup.message[at]);
        length += lookup.message[at];
        text[length++] = '.';
    }
    text[length != 0 ? length - 1U : 0] = '\0';

    return text;
}

static void test_names(void)
{
    static const char *const bad[] = {"",    ".",     "..",  "a..b",        ".a",
                                      "a b", "a\\.b", "a/b", "caf\xC3\xA9", "a\nb",
                                      "a@b", "a.b..", "[1]", "a`b",         "a{b"};
    char longest[300];

    (void) begin_with("printer", 1, "lan");
    host_expect_string("a name alone is one of this network's", asked_name(), "printer.lan");
    (void) begin_with("printer", 1, "my.home.example");
    host_expect_string("however long that one's is", asked_name(), "printer.my.home.example");
    (void) begin_with("printer.", 1, "lan");
    host_expect_string("but for a dot at the end", asked_name(), "printer");
    (void) begin_with("www.example", 1, "lan");
    host_expect_string("one with a dot is whole", asked_name(), "www.example");
    (void) begin_with("www.example.", 1, "lan");
    host_expect_string("with one at its end too", asked_name(), "www.example");
    (void) begin_with("printer", 1, "");
    host_expect_string("and any is in a network without a name", asked_name(), "printer");
    (void) begin_with("A-1_b.Example", 1, "");
    host_expect_string("what a host's name may have is left as it is", asked_name(),
                       "A-1_b.Example");

    for (uint32_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        host_expect_u32("what is no name is none", begin_with(bad[i], 1, "lan"),
                        NET_ERROR_NO_SUCH_NAME);
    }

    /* As much as a request can hold. */
    static char endless[0x10000];

    memset(endless, 'a', sizeof(endless) - 1U);
    for (uint32_t i = 20; i < sizeof(endless) - 1U; i += 21U) {
        endless[i] = '.';
    }
    host_expect_u32("a name without an end is none", begin_with(endless, 1, "lan"),
                    NET_ERROR_NO_SUCH_NAME);

    /* 63 characters are a label's most, and 253 a name's, dots and all. */
    memset(longest, 'a', sizeof(longest));
    longest[63] = '\0';
    host_expect_u32("a part of 63", begin_with(longest, 1, ""), 0);
    longest[63] = 'a';
    longest[64] = '\0';
    host_expect_u32("and none of 64", begin_with(longest, 1, ""), NET_ERROR_NO_SUCH_NAME);
    memset(longest, 'a', sizeof(longest));
    longest[63] = longest[127] = longest[191] = '.';
    longest[253] = '\0';
    host_expect_u32("a name of 253", begin_with(longest, 1, ""), 0);
    host_expect_string("is asked for whole", asked_name(), longest);
    host_expect_u32("in the longest message", lookup.message_length, LOOKUP_MESSAGE_SIZE);
    longest[253] = 'a';
    longest[254] = '\0';
    host_expect_u32("and none of 254", begin_with(longest, 1, ""), NET_ERROR_NO_SUCH_NAME);
    longest[252] = '.';
    longest[253] = 'a';
    host_expect_u32("wherever its dots are", begin_with(longest, 1, ""), NET_ERROR_NO_SUCH_NAME);
    memset(longest, 'a', 60);
    longest[60] = '\0';

    char domain[256];

    memset(domain, 'b', sizeof(domain));
    domain[63] = domain[127] = '.';
    domain[191] = '\0';
    host_expect_u32("with its network's behind it too", begin_with(longest, 1, domain), 0);
    longest[60] = 'a';
    longest[61] = 'a';
    longest[62] = '\0';
    host_expect_u32("or not", begin_with(longest, 1, domain), NET_ERROR_NO_SUCH_NAME);

    static const char *const here[] = {"localhost", "LocalHost", "localhost."};

    for (uint32_t i = 0; i < 3U; i++) {
        NetAddress to;

        host_expect_u32("this machine's name for itself", begin_with(here[i], 1, "lan"), 0);
        host_expect("needs no server", lookup.over && !lookup_ask(&lookup, clock_now, &to));
        host_expect("and is this machine",
                    lookup.error == 0 && lookup.found.count == 1 &&
                        memcmp(lookup.found.addresses[0].bytes, "\x7F\0\0\1", 4) == 0);
    }
    host_expect_string("by that name", lookup.found.name, "localhost");
    (void) begin_with("localhos", 1, "");
    host_expect("which is just that one", !lookup.over);

    host_expect_u32("with no server nobody can be asked", begin_with("a.example", 0, ""),
                    NET_ERROR_NAME_LATER);
}

static void test_address_question(void)
{
    static const struct
    {
        uint8_t bytes[4];
        const char *name;
    } cases[] = {
        {{10, 0, 2, 3}, "3.2.0.10.in-addr.arpa"},
        {{255, 199, 100, 0}, "0.100.199.255.in-addr.arpa"},
    };
    NetConfiguration network = network_of(1, "lan");
    NetAddress address = {.family = NET_FAMILY_IPV4, .length = 4};

    for (uint32_t i = 0; i < 2U; i++) {
        memcpy(address.bytes, cases[i].bytes, 4);
        host_expect_u32("an address has a name too",
                        lookup_begin_address(&lookup, &address, &network, NUMBER), 0);
        host_expect_string("which is asked for backwards", asked_name(), cases[i].name);
        host_expect_u32("as a pointer", lookup.message[lookup.message_length - 3U], TYPE_PTR);
    }
    address.family = NET_FAMILY_IPV6;
    address.length = 16;
    host_expect_u32("not yet of the longer ones",
                    lookup_begin_address(&lookup, &address, &network, NUMBER), NET_ERROR_FAMILY);
}

/* When whom is asked, in seconds, when nobody answers. */
static void test_silence(void)
{
    static const struct
    {
        uint32_t servers;
        uint32_t questions;
        uint32_t at[7];
    } cases[] = {
        {1, 4, {0, 2, 6, 10, 14}},
        {2, 4, {0, 2, 4, 8, 12}},
        {3, 6, {0, 2, 4, 6, 10, 14, 18}},
    };

    for (uint32_t i = 0; i < 3U; i++) {
        NetAddress to;
        uint64_t start;

        begin("info.cern.ch", cases[i].servers);
        start = clock_now;
        for (uint32_t j = 0; j < cases[i].questions; j++) {
            host_expect("a question is due", lookup_ask(&lookup, clock_now, &to));
            host_expect_u64("after its time", clock_now - start, cases[i].at[j] * SECOND);
            host_expect("to each server in its turn",
                        memcmp(&to, &servers[j % cases[i].servers], sizeof(to)) == 0);
            host_expect("and no sooner", !lookup_ask(&lookup, lookup_due(&lookup) - 1U, &to));
            clock_now = lookup_due(&lookup);
        }
        host_expect("then it is over", !lookup_ask(&lookup, clock_now, &to) && lookup.over);
        host_expect_u64("in the end", clock_now - start, cases[i].at[cases[i].questions] * SECOND);
        host_expect_u32("with nobody's answer", lookup.error, NET_ERROR_NAME_LATER);
        host_expect("and nothing more is due", lookup_due(&lookup) == UINT64_MAX);
    }
}

static void test_answers(void)
{
    Message message;
    NetAddress to;

    begin("info.cern.ch", 1);
    (void) lookup_ask(&lookup, clock_now, &to);
    put_head(&message, ANSWER, 1);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_address(&message, ">12", 7);
    give(&message, &servers[0]);
    host_expect("an answer ends it", lookup.over && lookup.error == 0);
    host_expect("with the address", lookup.found.count == 1 && found_last(0, 7));
    host_expect_string("of that name", lookup.found.name, "info.cern.ch");
    host_expect_string("and no other", lookup.found.alias, "");
    host_expect("and nobody is asked again", !lookup_ask(&lookup, clock_now + 60U * SECOND, &to) &&
                                                 lookup_due(&lookup) == UINT64_MAX);
    put_head(&message, ANSWER | NO_SUCH_NAME, 0);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    give(&message, &servers[0]);
    host_expect_u32("a second answer comes too late", lookup.error, 0);

    /* As many as there is room for, in their order. */
    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 18);
    put_question(&message, "INFO.Cern.CH", TYPE_A, CLASS_IN);
    put_address(&message, "iNfO.cern.ch", 1);
    for (uint32_t i = 1; i < 18U; i++) {
        put_address(&message, ">12", i + 1U);
    }
    give(&message, &servers[0]);
    host_expect("a name is the same in large letters", lookup.over && lookup.error == 0);
    host_expect_u32("a host may have many addresses", lookup.found.count, 16);
    host_expect("which stay in their order", found_last(0, 1) && found_last(15, 16));

    /* What comes with them for other reasons. */
    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 5);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_record(&message, "info.cern.ch", TYPE_AAAA, CLASS_IN, 16);
    message.length += 16U;
    put_record(&message, "info.cern.ch", TYPE_A, CLASS_CHAOS, 4);
    message.length += 4U;
    put_record(&message, "info.cern.ch", TYPE_A, CLASS_IN, 3);
    message.length += 3U;
    put_address(&message, "other.cern.ch", 66);
    put_address(&message, "info.cern.ch", 9);
    give(&message, &servers[0]);
    host_expect("only what was asked for counts",
                lookup.error == 0 && lookup.found.count == 1 && found_last(0, 9));

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 0);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_address(&message, "info.cern.ch", 66);
    message.bytes[11] = 1;
    give(&message, &servers[0]);
    host_expect_u32("beside the answer nothing is one", lookup.error, NET_ERROR_NO_ADDRESS);
}

static void test_links(void)
{
    Message message;

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 3);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, ">12", TYPE_CNAME, "www>17");
    put_link(&message, "www.cern.ch", TYPE_CNAME, "host-1.example");
    put_address(&message, "host-1.example", 5);
    give(&message, &servers[0]);
    host_expect("a name may stand for another",
                lookup.over && lookup.error == 0 && found_last(0, 5));
    host_expect_string("whose own is told", lookup.found.name, "host-1.example");
    host_expect_string("with the one asked for", lookup.found.alias, "info.cern.ch");

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 4);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_address(&message, "c.example", 5);
    put_address(&message, "x.example", 66);
    put_link(&message, "b.example", TYPE_CNAME, "c.example");
    put_link(&message, "info.cern.ch", TYPE_CNAME, "b.example");
    give(&message, &servers[0]);
    host_expect("in whatever order they come",
                lookup.error == 0 && lookup.found.count == 1 && found_last(0, 5));

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 2);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, "info.cern.ch", TYPE_CNAME, "b.example");
    put_link(&message, "b.example", TYPE_CNAME, "info.cern.ch");
    give(&message, &servers[0]);
    host_expect("but not in a ring", lookup.over);
    host_expect_u32("which has no address", lookup.error, NET_ERROR_NO_ADDRESS);

    for (uint32_t links = 8; links <= 9U; links++) {
        char name[2] = "a";
        char next[2] = "b";

        begin("a.", 1);
        put_head(&message, ANSWER, links + 1U);
        put_question(&message, "a", TYPE_A, CLASS_IN);
        for (uint32_t i = 0; i < links; i++) {
            put_link(&message, name, TYPE_CNAME, next);
            name[0]++;
            next[0]++;
        }
        put_address(&message, name, 5);
        give(&message, &servers[0]);
        host_expect_u32("eight are enough", lookup.error, links == 8U ? 0 : NET_ERROR_NO_ADDRESS);
    }

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 2);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, "info.cern.ch", TYPE_CNAME, "$(reboot).example");
    put_address(&message, "$(reboot).example", 5);
    give(&message, &servers[0]);
    host_expect("a name with more in it than a name has", lookup.error == 0 && found_last(0, 5));
    host_expect_string("is not handed on", lookup.found.name, "info.cern.ch");
    host_expect_string("nor is there another then", lookup.found.alias, "");
}

/* What is no answer to the question, whoever sent it: the question stands. */
static void test_others(void)
{
    static const NetAddress odd[] = {
        {.family = NET_FAMILY_IPV4, .length = 4, .port = 53, .bytes = {10, 0, 0, 3}},
        {.family = NET_FAMILY_IPV4, .length = 4, .port = 5353, .bytes = {10, 0, 0, 2}},
        {.family = NET_FAMILY_IPV6, .length = 16, .port = 53, .bytes = {10, 0, 0, 2}},
    };
    static const struct
    {
        uint32_t at;
        uint32_t value;
        const char *what;
    } changes[] = {
        {0, 0xBF, "another number"},
        {1, 0xEE, "or half of it"},
        {2, 0x01, "a question"},
        {2, 0x91, "another kind of question's answer"},
        {5, 0, "one without the question"},
        {13, 'x', "another name's"},
        {27, 28, "another type's"},
        {29, 3, "another class's"},
    };
    Message message;

    for (uint32_t i = 0; i < sizeof(changes) / sizeof(changes[0]) + 3U; i++) {
        begin("info.cern.ch", 1);
        put_head(&message, ANSWER, 1);
        put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
        put_address(&message, "info.cern.ch", 66);
        if (i < 3U) {
            give(&message, &odd[i]);
            host_expect("nobody else is heard", !lookup.over);
        } else {
            message.bytes[changes[i - 3U].at] = (uint8_t) changes[i - 3U].value;
            give(&message, &servers[0]);
            host_expect(changes[i - 3U].what, !lookup.over);
        }
        host_expect_u32("and nothing is kept of it", lookup.found.count, 0);
        put_head(&message, ANSWER, 1);
        put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
        put_address(&message, "info.cern.ch", 7);
        give(&message, &servers[0]);
        host_expect("before the answer comes",
                    lookup.over && lookup.found.count == 1 && found_last(0, 7));
    }

    /* More than a server sends, and something behind the end. */
    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 40);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    for (uint32_t i = 0; i < 40U; i++) {
        put_address(&message, ">12", i);
    }
    host_expect("an answer longer than asked for", message.length > LOOKUP_ANSWER_SIZE);
    give(&message, &servers[0]);
    host_expect("is none", !lookup.over);
}

static void refuse_as(uint32_t server, uint32_t code)
{
    Message message;

    put_head(&message, ANSWER | code, 0);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    give(&message, &servers[server]);
}

static void test_refusals(void)
{
    static const uint32_t codes[][2] = {{FORMAT_ERROR, NET_ERROR_NAME_REFUSED},
                                        {SERVER_FAILED, NET_ERROR_NAME_LATER},
                                        {NO_SUCH_NAME, NET_ERROR_NO_SUCH_NAME},
                                        {4, NET_ERROR_NAME_REFUSED},
                                        {REFUSED, NET_ERROR_NAME_REFUSED},
                                        {0, NET_ERROR_NO_ADDRESS},
                                        {15, NET_ERROR_NAME_REFUSED}};
    NetAddress to;

    for (uint32_t i = 0; i < sizeof(codes) / sizeof(codes[0]); i++) {
        begin("info.cern.ch", 1);
        (void) lookup_ask(&lookup, clock_now, &to);
        refuse_as(0, codes[i][0]);
        host_expect("the only server's word ends it", lookup.over);
        host_expect_u32("with what it says", lookup.error, codes[i][1]);
    }

    /* Of several, the next one is asked at once. */
    begin("info.cern.ch", 3);
    (void) lookup_ask(&lookup, clock_now, &to);
    clock_now += SECOND;
    refuse_as(0, SERVER_FAILED);
    host_expect("one that fails is not the last word", !lookup.over);
    host_expect("the next is asked", lookup_ask(&lookup, clock_now, &to));
    host_expect("which is another", memcmp(&to, &servers[1], sizeof(to)) == 0);
    clock_now = lookup_due(&lookup);
    (void) lookup_ask(&lookup, clock_now, &to);
    host_expect("then the third", memcmp(&to, &servers[2], sizeof(to)) == 0);
    clock_now = lookup_due(&lookup);
    (void) lookup_ask(&lookup, clock_now, &to);
    host_expect("the first one has said what it can", memcmp(&to, &servers[1], sizeof(to)) == 0);
    refuse_as(1, REFUSED);
    (void) lookup_ask(&lookup, clock_now, &to);
    host_expect("the last one is left", memcmp(&to, &servers[2], sizeof(to)) == 0);
    refuse_as(2, SERVER_FAILED);
    host_expect_u32("until it says so too", lookup.over ? lookup.error : 0, NET_ERROR_NAME_LATER);

    begin("info.cern.ch", 2);
    (void) lookup_ask(&lookup, clock_now, &to);
    refuse_as(0, NO_SUCH_NAME);
    host_expect("that there is no such name is", lookup.over);

    /* The only one left stays silent. */
    begin("info.cern.ch", 2);
    (void) lookup_ask(&lookup, clock_now, &to);
    refuse_as(0, REFUSED);
    while (lookup_ask(&lookup, clock_now, &to)) {
        host_expect("a server that refused is left alone",
                    memcmp(&to, &servers[1], sizeof(to)) == 0);
        clock_now = lookup_due(&lookup);
    }
    host_expect_u32("the last word is the only one", lookup.error, NET_ERROR_NAME_REFUSED);
}

static void test_cut(void)
{
    Message message;
    NetAddress to;

    begin("info.cern.ch", 2);
    (void) lookup_ask(&lookup, clock_now, &to);
    put_head(&message, ANSWER | CUT, 1);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, "info.cern.ch", TYPE_CNAME, "b.example");
    give(&message, &servers[0]);
    host_expect("an answer cut before the address is none", !lookup.over);
    host_expect("so another is asked",
                lookup_ask(&lookup, clock_now, &to) && memcmp(&to, &servers[1], sizeof(to)) == 0);
    put_head(&message, ANSWER | CUT, 1);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_address(&message, "info.cern.ch", 8);
    give(&message, &servers[1]);
    host_expect("one cut behind it will do", lookup.error == 0 && found_last(0, 8));
}

static void ask_for_name(void)
{
    NetConfiguration network = network_of(1, "lan");
    NetAddress address = {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {192, 0, 2, 7}};

    clock_now = 100U * SECOND;
    (void) lookup_begin_address(&lookup, &address, &network, NUMBER);
}

static void test_name_of_address(void)
{
    static const char backwards[] = "7.2.0.192.in-addr.arpa";
    Message message;

    ask_for_name();
    put_head(&message, ANSWER, 2);
    put_question(&message, backwards, TYPE_PTR, CLASS_IN);
    put_link(&message, ">12", TYPE_PTR, "seven.example");
    put_link(&message, ">12", TYPE_PTR, "other.example");
    give(&message, &servers[0]);
    host_expect("an address has a name", lookup.over && lookup.error == 0);
    host_expect_string("the first of them", lookup.found.name, "seven.example");
    host_expect("which is that address's", lookup.found.count == 1 && found_last(0, 7));

    ask_for_name();
    put_head(&message, ANSWER, 2);
    put_question(&message, backwards, TYPE_PTR, CLASS_IN);
    put_link(&message, backwards, TYPE_CNAME, "7.sub.example");
    put_link(&message, "7.sub.example", TYPE_PTR, "seven.example");
    give(&message, &servers[0]);
    host_expect("by another's list too", lookup.error == 0);
    host_expect_string("where that stands", lookup.found.name, "seven.example");

    ask_for_name();
    put_head(&message, ANSWER, 1);
    put_question(&message, backwards, TYPE_PTR, CLASS_IN);
    put_link(&message, backwards, TYPE_PTR, "a;rm -rf.example");
    give(&message, &servers[0]);
    host_expect_u32("one that is no name is none", lookup.error, NET_ERROR_NO_ADDRESS);

    ask_for_name();
    put_head(&message, ANSWER, 1);
    put_question(&message, backwards, TYPE_PTR, CLASS_IN);
    put_link(&message, backwards, TYPE_PTR, "");
    give(&message, &servers[0]);
    host_expect_u32("nor is an empty one", lookup.error, NET_ERROR_NO_ADDRESS);

    ask_for_name();
    put_head(&message, ANSWER, 1);
    put_question(&message, backwards, TYPE_PTR, CLASS_IN);
    put_address(&message, backwards, 66);
    give(&message, &servers[0]);
    host_expect("nor is an address", lookup.error == NET_ERROR_NO_ADDRESS && found_last(0, 7));

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 1);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, "info.cern.ch", TYPE_PTR, "b.example");
    give(&message, &servers[0]);
    host_expect_u32("and a name where an address was asked for", lookup.error,
                    NET_ERROR_NO_ADDRESS);
}

/* Names that go round in circles or out of the message, and messages cut anywhere. */
static void test_hostile(void)
{
    static const char *const targets[] = {">41", ">39", ">500", ">16383", "a>41"};
    Message message;

    for (uint32_t i = 0; i < sizeof(targets) / sizeof(targets[0]); i++) {
        begin("info.cern.ch", 1);
        put_head(&message, ANSWER, 2);
        put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
        put_link(&message, ">12", TYPE_CNAME, targets[i]);
        put_address(&message, targets[i], 66);
        give(&message, &servers[0]);
        host_expect_u32("a name in a circle leads nowhere", lookup.found.count, 0);
    }

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 2);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, ">12", TYPE_CNAME, ">500");
    put_address(&message, ">12", 66);
    give(&message, &servers[0]);
    host_expect_u32("behind a broken record nothing counts", lookup.error, NET_ERROR_NO_ADDRESS);

    /* A label of bits, as were tried once; taken for one of 65 letters, it would be a name. */
    ask_for_name();
    put_head(&message, ANSWER, 1);
    put_question(&message, "7.2.0.192.in-addr.arpa", TYPE_PTR, CLASS_IN);
    put_record(&message, ">12", TYPE_PTR, CLASS_IN, 111);
    memset(message.bytes + message.length, 'a', 111);
    message.bytes[message.length] = 0x41;
    message.bytes[message.length + 15U] = '0';
    message.bytes[message.length + 64U] = '-';
    message.bytes[message.length + 66U] = 0;
    message.bytes[message.length + 110U] = 0;
    message.length += 111U;
    give(&message, &servers[0]);
    host_expect_u32("a name of bits is none", lookup.error, NET_ERROR_NO_ADDRESS);

    begin("info.cern.ch", 1);
    put_head(&message, ANSWER, 2);
    put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
    put_link(&message, ">12", TYPE_CNAME, "b.example");
    put_address(&message, "b.example", 5);

    uint32_t whole = message.length;

    message.length = whole + 1U;
    give(&message, &servers[0]);
    host_expect("a message with more behind it is none", !lookup.over);
    for (uint32_t length = 0; length < whole; length++) {
        message.length = length;
        give(&message, &servers[0]);
        host_expect("nor is a part of one", !lookup.over);
    }
    message.length = whole;
    give(&message, &servers[0]);
    host_expect("all of it is", lookup.over && found_last(0, 5));
}

/* Any bytes at all: no harm is done, and what is found makes sense. */
static void test_noise(void)
{
    static const char allowed[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_.";
    uint32_t seed = 11;
    uint32_t found = 0;

    for (uint32_t i = 0; i < 200000U; i++) {
        Message message;

        if (i % 3U == 0) {
            ask_for_name();
            put_head(&message, ANSWER, 2);
            put_question(&message, "7.2.0.192.in-addr.arpa", TYPE_PTR, CLASS_IN);
            put_link(&message, ">12", TYPE_CNAME, "7.sub.example");
            put_link(&message, "7.sub.example", TYPE_PTR, "seven>12");
        } else {
            (void) begin_with("info.cern.ch", 1, "");
            put_head(&message, ANSWER, 3);
            put_question(&message, "info.cern.ch", TYPE_A, CLASS_IN);
            put_link(&message, ">12", TYPE_CNAME, "www>17");
            put_address(&message, "www.cern.ch", 5);
            put_address(&message, "www.cern.ch", 6);
        }
        for (uint32_t change = 0; change < i % 5U; change++) {
            seed = seed * 1664525U + 1013904223U;
            /* What is behind the question most of the time, or the message is thrown away. */
            uint32_t from = (seed >> 28) != 0 ? 30U : 0U;

            message.bytes[from + (seed >> 8) % (message.length - from)] = (uint8_t) (seed >> 20);
        }
        give(&message, &servers[0]);
        if (!lookup.over || lookup.error != 0) {
            continue;
        }
        found++;
        if (lookup.found.count == 0 || lookup.found.count > NET_FOUND_ADDRESSES ||
            memchr(lookup.found.name, '\0', NET_NAME_SIZE) == NULL ||
            lookup.found.name[strspn(lookup.found.name, allowed)] != '\0') {
            host_expect("what is found makes sense", false);
            return;
        }
    }
    host_expect("and much of it is found all the same", found > 60000U);
}

void test_tcpip_names(void)
{
    test_question();
    test_names();
    test_address_question();
    test_silence();
    test_answers();
    test_links();
    test_others();
    test_refusals();
    test_cut();
    test_name_of_address();
    test_hostile();
    test_noise();
}
