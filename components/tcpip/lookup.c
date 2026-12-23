/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "lookup.h"

#include <stddef.h>
#include <string.h>

#include <arpa/nameser.h>

#include "bytes.h"

#define SECOND 1000000000ULL

/* Each server has a little time for its first answer, more for each after that. */
#define FIRST_WAIT (2U * SECOND)
#define LATER_WAIT (4U * SECOND)
#define ROUNDS 2U
#define QUESTIONS_LEAST 4U

/* How many names may stand for one another in one answer. */
#define LINKS_MAX 8U

#define MESSAGE_FLAGS 2U
#define MESSAGE_QUESTIONS 4U
/* What the server is to do: find out what it does not know. */
#define RECURSION_DESIRED 0x0100U

/* A name as messages have it: labels, each behind its length, and one of none. */
typedef struct
{
    ns_nname bytes;
    size_t size;
} WireName;

/* What NetBSD's code says has gone wrong, which nobody asks: it did not find what it looked for. */
int dns_errno;

/*
 * The characters of a host's name, and the underscore, which some have all the
 * same. Nothing else is asked for, or handed to a program from outside.
 */
static bool is_name_character(char character)
{
    char lower = (char) (character | 0x20);

    return (lower >= 'a' && lower <= 'z') || (character >= '0' && character <= '9') ||
           character == '-' || character == '_';
}

static bool has_dot(const char *name, uint32_t length)
{
    for (uint32_t i = 0; i < length; i++) {
        if (name[i] == '.') {
            return true;
        }
    }

    return false;
}

/* A name's labels behind what there is of the message; false for what is no name. */
static bool put_labels(Lookup *lookup, const char *name, uint32_t length)
{
    uint32_t size_at = lookup->message_length;
    uint32_t at = size_at + 1U;

    for (uint32_t i = 0; i <= length; i++) {
        if (i == length || name[i] == '.') {
            uint32_t size = at - size_at - 1U;

            if (size == 0 || size > NS_MAXLABEL) {
                return false;
            }
            lookup->message[size_at] = (uint8_t) size;
            size_at = at++;
        } else if (!is_name_character(name[i]) || at - NS_HFIXEDSZ >= NS_MAXCDNAME - 1U) {
            return false;
        } else {
            lookup->message[at++] = (uint8_t) name[i];
        }
    }
    lookup->message_length = size_at;

    return true;
}

/* The end of the name, and what is asked of it. */
static uint32_t put_rest(Lookup *lookup, uint32_t wanted)
{
    uint8_t *end = lookup->message + lookup->message_length;

    *end = 0;
    bytes_put_16(end + 1, wanted);
    bytes_put_16(end + 3, ns_c_in);
    lookup->message_length += 1U + NS_QFIXEDSZ;
    lookup->wanted = wanted;

    /* Without a server there will be no answer: the next network may have one. */
    return lookup->servers_count != 0 ? 0 : NET_ERROR_NAME_LATER;
}

static void begin(Lookup *lookup, const NetConfiguration *network, uint16_t number)
{
    memset(lookup, 0, sizeof(*lookup));
    bytes_put_16(lookup->message, number);
    bytes_put_16(lookup->message + MESSAGE_FLAGS, RECURSION_DESIRED);
    bytes_put_16(lookup->message + MESSAGE_QUESTIONS, 1);
    lookup->message_length = NS_HFIXEDSZ;
    lookup->error = NET_ERROR_NAME_LATER;
    for (uint32_t i = 0; i < NET_NAME_SERVERS; i++) {
        if (network->name_servers[i].family != 0) {
            NetAddress *server = &lookup->servers[lookup->servers_count++];

            *server = network->name_servers[i];
            server->port = NS_DEFAULTPORT;
        }
    }
}

static void finish(Lookup *lookup, uint32_t error)
{
    lookup->over = true;
    lookup->error = error;
}

/* This machine's name for itself, which no server is to answer for (RFC 6761). */
static bool is_localhost(const char *name, uint32_t length)
{
    static const char localhost[] = "localhost";

    if (length != sizeof(localhost) - 1U) {
        return false;
    }
    for (uint32_t i = 0; i < length; i++) {
        if ((name[i] | 0x20) != localhost[i]) {
            return false;
        }
    }

    return true;
}

uint32_t lookup_begin_name(Lookup *lookup, const char *name, uint32_t length,
                           const NetConfiguration *network, uint16_t number)
{
    bool whole = length != 0 && name[length - 1U] == '.';

    begin(lookup, network, number);
    if (whole) {
        length--;
    }
    if (is_localhost(name, length)) {
        memcpy(lookup->found.name, name, length);
        lookup->found.count = 1;
        lookup->found.addresses[0] =
            (NetAddress) {.family = NET_FAMILY_IPV4, .length = 4, .bytes = {127, 0, 0, 1}};
        finish(lookup, 0);
        return 0;
    }
    if (!put_labels(lookup, name, length)) {
        return NET_ERROR_NO_SUCH_NAME;
    }
    if (!whole && !has_dot(name, length) && network->domain[0] != '\0' &&
        !put_labels(lookup, network->domain, (uint32_t) strlen(network->domain))) {
        return NET_ERROR_NO_SUCH_NAME;
    }

    return put_rest(lookup, ns_t_a);
}

/* 10.0.2.3 is asked for as 3.2.0.10.in-addr.arpa. */
uint32_t lookup_begin_address(Lookup *lookup, const NetAddress *address,
                              const NetConfiguration *network, uint16_t number)
{
    static const char behind[] = "in-addr.arpa";

    if (address->family != NET_FAMILY_IPV4 || address->length != 4U) {
        return NET_ERROR_FAMILY;
    }

    begin(lookup, network, number);
    for (uint32_t i = address->length; i-- != 0;) {
        char digits[3];
        uint32_t first = sizeof(digits);
        uint32_t value = address->bytes[i];

        do {
            digits[--first] = (char) ('0' + value % 10U);
            value /= 10U;
        } while (value != 0);
        (void) put_labels(lookup, digits + first, sizeof(digits) - first);
    }
    (void) put_labels(lookup, behind, sizeof(behind) - 1U);
    lookup->found.count = 1;
    lookup->found.addresses[0] = *address;

    return put_rest(lookup, ns_t_ptr);
}

uint64_t lookup_due(const Lookup *lookup)
{
    return lookup->over ? UINT64_MAX : lookup->ask_at;
}

bool lookup_ask(Lookup *lookup, uint64_t now, NetAddress *to)
{
    uint32_t questions = ROUNDS * lookup->servers_count;
    uint32_t server;

    if (lookup->over || now < lookup->ask_at) {
        return false;
    }
    if (questions < QUESTIONS_LEAST) {
        questions = QUESTIONS_LEAST;
    }
    do {
        if (lookup->asked == questions) {
            finish(lookup, lookup->error);
            return false;
        }
        server = lookup->asked++ % lookup->servers_count;
    } while ((lookup->refused & 1U << server) != 0);

    lookup->ask_at = now + (lookup->asked <= lookup->servers_count ? FIRST_WAIT : LATER_WAIT);
    *to = lookup->servers[server];

    return true;
}

static bool same_name(const WireName *one, const ns_rr2 *record)
{
    return ns_name_eq(one->bytes, one->size, record->nname, record->nnamel) == 1;
}

/* As text; false when it has more in it than a host's name may. */
static bool name_text(const WireName *name, char out[NET_NAME_SIZE])
{
    uint32_t at = 0;
    uint32_t length = 0;

    for (uint32_t size = name->bytes[0]; size != 0; size = name->bytes[at]) {
        if (size > NS_MAXLABEL) {
            return false;
        }
        for (uint32_t i = 1; i <= size; i++) {
            char character = (char) name->bytes[at + i];

            if (!is_name_character(character)) {
                return false;
            }
            out[length++] = character;
        }
        at += size + 1U;
        out[length++] = '.';
    }
    out[length != 0 ? length - 1U : 0] = '\0';

    return length != 0;
}

/* The records about one name: whether the answer is among them, or where it goes on. */
typedef struct
{
    bool answered;
    bool linked;
    WireName link;
} Records;

static void read_records(Lookup *lookup, ns_msg *message, const WireName *name, Records *out)
{
    static ns_rr2 record;

    out->answered = false;
    out->linked = false;
    for (int i = 0; i < ns_msg_count(*message, ns_s_an); i++) {
        if (ns_parserr2(message, ns_s_an, i, &record) != 0) {
            return;
        }
        if (record.rr_class != ns_c_in || !same_name(name, &record)) {
            continue;
        }
        if (record.type == ns_t_a && (uint32_t) record.type == lookup->wanted &&
            record.rdlength == NS_INADDRSZ && lookup->found.count < NET_FOUND_ADDRESSES) {
            NetAddress *address = &lookup->found.addresses[lookup->found.count++];

            *address = (NetAddress) {.family = NET_FAMILY_IPV4, .length = NS_INADDRSZ};
            memcpy(address->bytes, record.rdata, NS_INADDRSZ);
            out->answered = true;
        } else if (record.type == ns_t_cname || record.type == ns_t_ptr) {
            WireName target;

            if (ns_name_unpack2(ns_msg_base(*message), ns_msg_end(*message), record.rdata,
                                target.bytes, sizeof(target.bytes), &target.size) < 0) {
                return;
            }
            if (record.type == ns_t_cname) {
                out->link = target;
                out->linked = true;
            } else if (lookup->wanted == ns_t_ptr && !out->answered) {
                out->answered = name_text(&target, lookup->found.name);
            }
        }
    }
}

/* From the name asked for, by the names it stands for, to one that has what is wanted. */
static bool read_answer(Lookup *lookup, ns_msg *message, const WireName *asked)
{
    static WireName name;
    static Records records;

    name = *asked;
    for (uint32_t links = 0; links <= LINKS_MAX; links++) {
        read_records(lookup, message, &name, &records);
        if (records.answered) {
            /* The name that has them is the host's own; one that is none is not handed on. */
            if (lookup->wanted == ns_t_a && !name_text(&name, lookup->found.name)) {
                (void) name_text(asked, lookup->found.name);
            } else if (lookup->wanted == ns_t_a && links != 0) {
                (void) name_text(asked, lookup->found.alias);
            }
            return true;
        }
        if (!records.linked) {
            return false;
        }
        name = records.link;
    }

    return false;
}

/* The server's place among those asked, or NET_NAME_SERVERS for anybody else. */
static uint32_t server_of(const Lookup *lookup, const NetAddress *from)
{
    for (uint32_t i = 0; i < lookup->servers_count; i++) {
        const NetAddress *server = &lookup->servers[i];

        if (from->family == server->family && from->port == server->port &&
            memcmp(from->bytes, server->bytes, sizeof(from->bytes)) == 0) {
            return i;
        }
    }

    return NET_NAME_SERVERS;
}

/* Whether the message answers this very question: whoever guesses must guess all of it. */
static bool answers(const Lookup *lookup, ns_msg *message, WireName *asked)
{
    static ns_rr2 question;

    asked->size = lookup->message_length - NS_HFIXEDSZ - NS_QFIXEDSZ;
    memcpy(asked->bytes, lookup->message + NS_HFIXEDSZ, asked->size);

    return ns_msg_id(*message) == bytes_get_16(lookup->message) &&
           ns_msg_getflag(*message, ns_f_qr) == 1 &&
           ns_msg_getflag(*message, ns_f_opcode) == ns_o_query &&
           ns_parserr2(message, ns_s_qd, 0, &question) == 0 && same_name(asked, &question) &&
           (uint32_t) question.type == lookup->wanted && question.rr_class == ns_c_in;
}

/* One that cannot answer: the next is asked at once, if there is one that has not said so. */
static void refuse(Lookup *lookup, uint32_t server, uint32_t error, uint64_t now)
{
    lookup->refused |= 1U << server;
    lookup->error = error;
    if (lookup->refused == (1U << lookup->servers_count) - 1U) {
        finish(lookup, error);
    } else {
        lookup->ask_at = now;
    }
}

void lookup_answer(Lookup *lookup, const NetAddress *from, const uint8_t *bytes, uint32_t length,
                   uint64_t now)
{
    static WireName asked;
    static ns_msg message;
    uint32_t server = server_of(lookup, from);

    if (lookup->over || server == NET_NAME_SERVERS || length > LOOKUP_ANSWER_SIZE ||
        ns_initparse(bytes, (int) length, &message) != 0 || !answers(lookup, &message, &asked)) {
        return;
    }

    switch (ns_msg_getflag(message, ns_f_rcode)) {
    case ns_r_noerror:
        if (read_answer(lookup, &message, &asked)) {
            finish(lookup, 0);
        } else if (ns_msg_getflag(message, ns_f_tc) != 0) {
            /* What was cut off may have had it. */
            refuse(lookup, server, NET_ERROR_NAME_LATER, now);
        } else {
            finish(lookup, NET_ERROR_NO_ADDRESS);
        }
        break;
    case ns_r_nxdomain:
        finish(lookup, NET_ERROR_NO_SUCH_NAME);
        break;
    case ns_r_servfail:
        refuse(lookup, server, NET_ERROR_NAME_LATER, now);
        break;
    default:
        refuse(lookup, server, NET_ERROR_NAME_REFUSED, now);
        break;
    }
}

void lookup_unreachable(Lookup *lookup, const NetAddress *to, uint64_t now)
{
    refuse(lookup, server_of(lookup, to), NET_ERROR_NAME_LATER, now);
}
