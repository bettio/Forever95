/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * Two things go on side by side, each with a time at which it goes on. A lease
 * is looked for, asked for, held and renewed, as RFC 2131 has it. And an
 * address, wherever it is from, is a candidate first: the others on the
 * network are asked for it, and only when none answers is it used. So the
 * machine can take an address of its own while it goes on looking for a
 * server, whose lease then takes that one's place.
 */

#include "address.h"

#include <stddef.h>
#include <string.h>

#include "arp.h"
#include "dhcp.h"

#define NEVER UINT64_MAX
#define MILLISECOND 1000000U
#define SECOND 1000000000ULL
#define MINUTE (60U * SECOND)

/* An answer is waited for 4 seconds, then twice as long each time up to 64, give or take one. */
#define PATIENCE_MS 4000U
#define PATIENCE_DOUBLINGS 4U
#define PATIENCE_SPREAD_MS 1000U

/* How often one server is asked for the same address before any other will do. */
#define REQUESTS 2U

/* RFC 2131 has a client wait before it asks again for one that turned out to be taken. */
#define AFTER_DECLINE (10U * SECOND)

/* What a lease is taken for whose server does not say how long it is. */
#define LEASE_UNTOLD 3600U

/*
 * After this many questions that led to nothing, 12 seconds when nobody
 * answers at all, the machine takes an address of its own, from the hosts of
 * 169.254.0.0/16 but the first and the last 256.
 */
#define MISSES_BEFORE_OWN 2U
#define OWN_FIRST 0xA9FE0100U
#define OWN_COUNT 0xFE00U
#define OWN_PREFIX 16U
#define OWN_BEGIN_MS 1000U

/* When so many of them were taken, something on the network says so of all: one a minute then. */
#define OWN_TRIES 10U

#define ANNOUNCEMENTS 2U
#define ANNOUNCEMENTS_APART (2U * SECOND)
#define DEFENCES_APART (10U * SECOND)

/* An address with what goes with it. There is nothing between its parts, and nothing behind the
 * domain but zeros, so that two can be compared whole. */
typedef struct
{
    uint32_t from;
    uint32_t address;
    uint32_t prefix;
    uint32_t gateway;
    uint32_t name_servers[NET_NAME_SERVERS];
    char domain[NET_NAME_SIZE];
} Place;

/* Of one that is lent: by whom, how to reach that one, since when, for how many seconds, and until
 * when. NEVER for any other. */
typedef struct
{
    uint32_t server;
    uint8_t server_hardware[DHCP_HARDWARE_SIZE];
    uint64_t lent_at;
    uint32_t seconds;
    uint64_t renew_at;
    uint64_t rebind_at;
    uint64_t ends_at;
} Terms;

typedef struct
{
    Place place;
    Terms terms;
} Holding;

/* How a candidate is asked for: how often, how far apart, and how long the last one's answer has.
 */
typedef struct
{
    uint32_t probes;
    uint32_t apart_ms;
    uint32_t spread_ms;
    uint32_t last_ms;
} Pace;

/* RFC 2131's names for the states a lease goes through, but for the first and Probing. */
typedef enum
{
    /* There is no link, or the address is not to come from a server. */
    LeaseNone,
    LeaseSelecting,
    LeaseRequesting,
    /* Lent, and a candidate still. */
    LeaseProbing,
    LeaseBound,
    LeaseRenewing,
    LeaseRebinding
} lease_state_t;

/* No server has seen to this one: nothing but the probes keeps two machines from it (RFC 3927). */
static const Pace own_pace = {.probes = 3, .apart_ms = 1000, .spread_ms = 1000, .last_ms = 2000};

/* Whoever gave this one has seen to it, and the machine waits for its network. */
static const Pace given_pace = {.probes = 2, .apart_ms = 250, .spread_ms = 0, .last_ms = 250};

static const Holding nothing = {
    .terms = {.renew_at = NEVER, .rebind_at = NEVER, .ends_at = NEVER},
};

static const AddressClient *client;
static uint8_t hardware[DHCP_HARDWARE_SIZE];
static bool link;

/* Where the address is to come from; what was typed in, all of it or what is to go before a
 * server's word, and whether that address was taken. */
static uint32_t wanted_from;
static Holding typed;
static bool typed_taken;

static Holding in_use;
static uint32_t announcements;
static uint64_t announce_at;
static uint64_t defended_until;

static Holding candidate;
static const Pace *pace;
static uint32_t probes;
static uint64_t probe_at;
static uint32_t own_tries;

static lease_state_t lease;
static uint64_t ask_at;
static uint32_t transaction;
/* How often this state's question was asked, and when it was first: a lease counts from there. */
static uint32_t asked;
static uint64_t asked_at;
/* How many questions have led to nothing, and since when; what the messages say of that. */
static uint32_t misses;
static uint64_t missing_since;
static uint32_t waited;
/* The address requested, and the server that offered it, 0 for one that was lent before. */
static uint32_t offered;
static uint32_t offered_by;
static uint32_t lent_last;

static NetAddress ipv4(uint32_t address)
{
    NetAddress out = {.family = NET_FAMILY_IPV4, .length = 4};

    if (address == 0) {
        return (NetAddress) {.family = 0};
    }
    for (uint32_t i = 0; i < 4U; i++) {
        out.bytes[i] = (uint8_t) (address >> (24U - 8U * i));
    }

    return out;
}

/* False for one of another family; an address that is none is 0. */
static bool read_ipv4(const NetAddress *address, uint32_t *out)
{
    *out = 0;
    if (address->family == 0) {
        return true;
    }
    for (uint32_t i = 0; i < 4U; i++) {
        *out = *out << 8 | address->bytes[i];
    }

    return address->family == NET_FAMILY_IPV4 && address->length == 4U && *out != 0;
}

static uint32_t mask_of(uint32_t prefix)
{
    return prefix == 0 ? 0 : 0xFFFFFFFFU << (32U - prefix);
}

/* What is no mask at all is taken for that of the address's class, as before there were any. */
static uint32_t prefix_of(uint32_t mask, uint32_t address)
{
    uint32_t prefix = 0;

    while (prefix < 32U && (mask & 0x80000000U >> prefix) != 0) {
        prefix++;
    }
    if (prefix != 0 && mask == mask_of(prefix)) {
        return prefix;
    }
    if (address >> 31 == 0) {
        return 8;
    }

    return address >> 30 == 2U ? 16 : 24;
}

/* One machine's, neither the network's own nor everybody's on it. */
static bool is_host(uint32_t address, uint32_t prefix)
{
    uint32_t first = address >> 24;
    uint32_t rest = address & ~mask_of(prefix);

    return first != 0 && first != 127U && first < 224U &&
           (prefix > 30U || (rest != 0 && rest != ~mask_of(prefix)));
}

static bool is_gateway(uint32_t gateway, const Place *place)
{
    return is_host(gateway, place->prefix) && gateway != place->address &&
           ((gateway ^ place->address) & mask_of(place->prefix)) == 0;
}

/* As much of it as can be the end of a name: some give several, or a dot at the end. */
static void read_domain(const char *from, char out[NET_NAME_SIZE])
{
    uint32_t length = 0;

    while (length < NET_NAME_SIZE - 1U) {
        char character = from[length];
        char lower = (char) (character | 0x20);

        if (!((lower >= 'a' && lower <= 'z') || (character >= '0' && character <= '9') ||
              character == '-' || character == '_' || (character == '.' && length != 0))) {
            break;
        }
        out[length++] = character;
    }
    while (length != 0 && out[length - 1U] == '.') {
        out[--length] = '\0';
    }
}

static uint64_t patience(uint32_t tries)
{
    uint32_t doublings = tries < PATIENCE_DOUBLINGS ? tries : PATIENCE_DOUBLINGS;
    uint32_t least = (PATIENCE_MS << doublings) - PATIENCE_SPREAD_MS;

    return (uint64_t) (least + client->random(2U * PATIENCE_SPREAD_MS + 1U)) * MILLISECOND;
}

static void send_arp(uint32_t sender, uint32_t target)
{
    uint8_t frame[ARP_FRAME_SIZE];

    arp_write_request(frame, hardware, sender, target);
    client->send(frame, sizeof(frame));
}

static void send_question(DhcpQuestion question)
{
    static uint8_t frame[DHCP_FRAME_SIZE];

    question.transaction = transaction;
    question.waited = waited;
    question.hardware = hardware;
    dhcp_write(frame, &question);
    client->send(frame, sizeof(frame));
}

/* A shift stands for the division, which takes a function that a component has not: 7 in 100 off.
 */
static uint32_t seconds_since(uint64_t then, uint64_t now)
{
    return (uint32_t) ((now - then) >> 30);
}

/* Exact, where the other need not be: a program shows it. */
static uint32_t whole_seconds(uint64_t time)
{
    uint32_t seconds = 0;

    for (uint32_t bit = 0x80000000U; bit != 0; bit >>= 1) {
        if (time >= bit * SECOND) {
            time -= bit * SECOND;
            seconds |= bit;
        }
    }

    return seconds;
}

static void use(const Holding *what)
{
    bool same = memcmp(&what->place, &in_use.place, sizeof(what->place)) == 0;

    in_use = *what;
    if (!same) {
        defended_until = 0;
        client->changed();
    }
}

static void lose(void)
{
    announce_at = NEVER;
    use(&nothing);
}

static void announce(uint64_t now)
{
    announcements = ANNOUNCEMENTS;
    announce_at = now;
}

static void probe(const Holding *what, const Pace *with, uint64_t after)
{
    candidate = *what;
    pace = with;
    probes = 0;
    probe_at = client->now() + after;
}

static void stop_probing(void)
{
    candidate = nothing;
    probe_at = NEVER;
}

/*
 * One of 169.254.x.x, which the machine gives itself. It comes from the
 * card's own address, so that it is the same at every start, and another each
 * time that one was taken. Introduced in Windows 98; not in Windows 95.
 */
static void probe_own(void)
{
    uint32_t hash = 0x811C9DC5U;
    uint64_t after = (uint64_t) client->random(OWN_BEGIN_MS + 1U) * MILLISECOND;
    Holding own = nothing;

    for (uint32_t i = 0; i < sizeof(hardware); i++) {
        hash = (hash ^ hardware[i]) * 0x01000193U;
    }
    hash = (hash ^ own_tries) * 0x01000193U;
    own.place.from = NET_FROM_ITSELF;
    own.place.address = OWN_FIRST + hash % OWN_COUNT;
    own.place.prefix = OWN_PREFIX;
    probe(&own, &own_pace, after + (own_tries < OWN_TRIES ? 0 : MINUTE));
}

/* Any server is asked for a lease, after a time. */
static void search(uint64_t after)
{
    uint64_t now = client->now();

    if (misses == 0) {
        missing_since = now;
    }
    lease = LeaseSelecting;
    asked = 0;
    transaction = client->random(UINT32_MAX);
    ask_at = now + after;
}

/* One server is asked for what it offered, or all for an address that was lent before. */
static void request(uint32_t address, uint32_t server)
{
    offered = address;
    offered_by = server;
    lease = LeaseRequesting;
    asked = 0;
    ask_at = client->now();
}

static void go_on_selecting(uint64_t now)
{
    if (asked++ != 0) {
        misses++;
    }
    waited = seconds_since(missing_since, now);
    send_question((DhcpQuestion) {.kind = DhcpDiscover, .wanted = lent_last});
    ask_at = now + patience(misses);
    if (misses >= MISSES_BEFORE_OWN && in_use.place.from == NET_FROM_NOWHERE &&
        candidate.place.from == NET_FROM_NOWHERE) {
        probe_own();
    }
}

static void go_on_requesting(uint64_t now)
{
    if (asked == REQUESTS) {
        misses++;
        search(0);
        return;
    }
    if (asked == 0) {
        asked_at = now;
    }
    send_question(
        (DhcpQuestion) {.kind = DhcpRequest, .wanted = offered, .offered_by = offered_by});
    ask_at = now + patience(asked++);
}

/* The one who lent it is asked for more time, and all once that has led to nothing for long. */
static void go_on_renewing(uint64_t now)
{
    const Terms *terms = &in_use.terms;

    if (lease == LeaseBound) {
        misses = 0;
        missing_since = now;
        lease = LeaseRenewing;
    }
    if (now >= terms->rebind_at) {
        lease = LeaseRebinding;
    }

    bool all = lease == LeaseRebinding;
    uint64_t until = all ? terms->ends_at : terms->rebind_at;
    uint64_t half = (until - now) / 2U;

    asked = 1;
    asked_at = now;
    waited = seconds_since(missing_since, now);
    transaction = client->random(UINT32_MAX);
    send_question((DhcpQuestion) {.kind = DhcpRequest,
                                  .current = in_use.place.address,
                                  .to = all ? 0 : terms->server,
                                  .to_hardware = terms->server_hardware});
    ask_at = now + (half > MINUTE ? half : MINUTE);
    if (ask_at > until) {
        ask_at = until;
    }
}

static void go_on_asking(uint64_t now)
{
    switch (lease) {
    case LeaseSelecting:
        go_on_selecting(now);
        break;
    case LeaseRequesting:
        go_on_requesting(now);
        break;
    case LeaseBound:
    case LeaseRenewing:
    case LeaseRebinding:
        go_on_renewing(now);
        break;
    default:
        /* Left from before: there is nobody to ask. */
        ask_at = NEVER;
        break;
    }
}

/* Asked for often enough, with no answer: nobody has it. */
static void go_on_probing(uint64_t now)
{
    if (probes < pace->probes) {
        probes++;
        send_arp(0, candidate.place.address);

        uint32_t wait = probes < pace->probes
                            ? pace->apart_ms + client->random(pace->spread_ms + 1U)
                            : pace->last_ms;

        probe_at = now + (uint64_t) wait * MILLISECOND;
        return;
    }

    Holding mine = candidate;

    stop_probing();
    if (mine.place.from == NET_FROM_LEASE) {
        lease = LeaseBound;
        ask_at = mine.terms.renew_at;
    }
    use(&mine);
    announce(now);
}

/* From the beginning: the cable is in, or something else is wanted. */
static void begin(void)
{
    stop_probing();
    announce_at = NEVER;
    lease = LeaseNone;
    misses = 0;
    waited = 0;
    typed_taken = false;
    if (!link) {
        return;
    }

    if (wanted_from == NET_FROM_FIXED) {
        if (in_use.place.from == NET_FROM_FIXED) {
            announce(client->now());
        } else {
            probe(&typed, &given_pace, 0);
        }
    } else if (wanted_from == NET_FROM_LEASE) {
        search(0);
        if (in_use.place.from == NET_FROM_LEASE) {
            request(in_use.place.address, 0);
        } else if (in_use.place.from == NET_FROM_ITSELF) {
            probe_own();
        }
    }
}

/* Another machine has what this one held, or was to hold. */
static void look_elsewhere(const Holding *taken)
{
    if (taken->place.from == NET_FROM_LEASE) {
        send_question((DhcpQuestion) {.kind = DhcpDecline,
                                      .wanted = taken->place.address,
                                      .offered_by = taken->terms.server});
        lent_last = 0;
        misses++;

        uint64_t wait = patience(misses);

        search(wait > AFTER_DECLINE ? wait : AFTER_DECLINE);
    } else if (taken->place.from == NET_FROM_ITSELF) {
        own_tries++;
        if (candidate.place.from == NET_FROM_NOWHERE) {
            probe_own();
        }
    } else {
        typed_taken = true;
        client->changed();
    }
}

static void candidate_taken(const uint8_t *by)
{
    Holding taken = candidate;
    NetAddress address = ipv4(taken.place.address);

    stop_probing();
    client->taken(&address, by);
    if (in_use.place.address == taken.place.address) {
        lose();
    }
    look_elsewhere(&taken);
}

/*
 * Another machine says that it has the address in use. It is told once that
 * this one has it. When it says so again soon, the two would go on for ever,
 * and this one gives way, but for an address that somebody typed in.
 */
static void defend(const uint8_t *from)
{
    uint64_t now = client->now();

    if (now >= defended_until) {
        NetAddress address = ipv4(in_use.place.address);

        defended_until = now + DEFENCES_APART;
        client->taken(&address, from);
        send_arp(in_use.place.address, in_use.place.address);
    } else if (in_use.place.from != NET_FROM_FIXED) {
        Holding taken = in_use;

        lose();
        look_elsewhere(&taken);
    }
}

/* Whether the stack had better not see it. */
static bool take_arp(const ArpPacket *packet)
{
    /* This machine's own come back from some networks. */
    if (memcmp(packet->sender_hardware, hardware, sizeof(hardware)) == 0) {
        return false;
    }

    if (candidate.place.from != NET_FROM_NOWHERE) {
        /* Another that is just about to take it has it as much as one that has. */
        bool wants = packet->request && packet->sender == 0 &&
                     packet->target == candidate.place.address &&
                     in_use.place.address != candidate.place.address;

        if (wants || packet->sender == candidate.place.address) {
            candidate_taken(packet->sender_hardware);
            return true;
        }
    }
    if (in_use.place.from != NET_FROM_NOWHERE && packet->sender == in_use.place.address) {
        defend(packet->sender_hardware);
        return true;
    }

    return false;
}

static bool read_place(const DhcpAnswer *answer, Place *out)
{
    uint32_t name_servers = 0;

    memset(out, 0, sizeof(*out));
    out->from = NET_FROM_LEASE;
    out->address = answer->address;
    out->prefix = prefix_of(answer->mask, answer->address);
    out->gateway = is_gateway(answer->gateway, out) ? answer->gateway : 0;
    for (uint32_t i = 0; i < NET_NAME_SERVERS; i++) {
        if (is_host(answer->name_servers[i], 32)) {
            out->name_servers[name_servers++] = answer->name_servers[i];
        }
    }
    read_domain(answer->domain, out->domain);

    return is_host(out->address, out->prefix);
}

static void read_terms(const DhcpAnswer *answer, Terms *out)
{
    uint32_t seconds = answer->lease != 0 ? answer->lease : LEASE_UNTOLD;
    uint64_t length = seconds * SECOND;
    uint64_t renew = length / 2U;
    uint64_t rebind = length - length / 8U;

    *out = nothing.terms;
    out->server = answer->server;
    memcpy(out->server_hardware, answer->server_hardware, sizeof(out->server_hardware));
    out->lent_at = asked_at;
    out->seconds = seconds;
    if (answer->renew_after != 0 && answer->renew_after < answer->rebind_after &&
        answer->rebind_after < seconds) {
        renew = answer->renew_after * SECOND;
        rebind = answer->rebind_after * SECOND;
    }
    /* Up to a sixteenth sooner: machines switched on together are not to ask together for ever. */
    renew -= renew / 16384U * client->random(1024);

    out->renew_at = asked_at + renew;
    out->rebind_at = asked_at + rebind;
    out->ends_at = asked_at + length;
}

/* The server may lend it to another at once (RFC 2131, 4.4.6). It answers nothing. */
static void give_back(void)
{
    const Terms *terms = &in_use.terms;

    transaction = client->random(UINT32_MAX);
    waited = 0;
    send_question((DhcpQuestion) {.kind = DhcpRelease,
                                  .current = in_use.place.address,
                                  .offered_by = terms->server,
                                  .to = terms->server,
                                  .to_hardware = terms->server_hardware});
}

static void lent(const DhcpAnswer *answer)
{
    Holding given;

    if (!read_place(answer, &given.place)) {
        return;
    }
    read_terms(answer, &given.terms);
    lent_last = given.place.address;

    /* More time for the address in use: nobody can have taken it meanwhile. */
    if (lease != LeaseRequesting && given.place.address == in_use.place.address) {
        lease = LeaseBound;
        ask_at = given.terms.renew_at;
        use(&given);
        return;
    }
    lease = LeaseProbing;
    probe(&given, &given_pace, 0);
}

/* The address is not for this machine, or not on this network. */
static void refused(void)
{
    if (in_use.place.from == NET_FROM_LEASE) {
        lose();
    }
    lent_last = 0;
    misses++;
    search(misses == 1U ? 0 : patience(misses));
}

static void take_answer(const DhcpAnswer *answer)
{
    if (asked == 0 || answer->transaction != transaction) {
        return;
    }

    if (lease == LeaseSelecting) {
        Place place;

        /* The first that makes sense: nothing tells a better one. */
        if (answer->kind == DhcpOffer && is_host(answer->server, 32) &&
            read_place(answer, &place)) {
            request(place.address, answer->server);
        }
        return;
    }
    if (lease < LeaseRequesting || lease == LeaseProbing || lease == LeaseBound ||
        (lease == LeaseRequesting && offered_by != 0 && answer->server != offered_by)) {
        return;
    }
    if (answer->kind == DhcpAck) {
        lent(answer);
    } else if (answer->kind == DhcpNak) {
        refused();
    }
}

void address_start(const uint8_t *with, const AddressClient *of)
{
    client = of;
    memcpy(hardware, with, sizeof(hardware));
    link = false;
    wanted_from = NET_FROM_LEASE;
    typed = nothing;
    in_use = nothing;
    defended_until = 0;
    own_tries = 0;
    lent_last = 0;
    begin();
}

void address_link(bool there)
{
    link = there;
    begin();
}

bool address_frame(const uint8_t *frame, uint32_t length)
{
    ArpPacket packet;
    DhcpAnswer answer;

    if (arp_read(frame, length, &packet)) {
        return take_arp(&packet);
    }
    if (wanted_from != NET_FROM_LEASE || !dhcp_is_answer(frame, length)) {
        return false;
    }
    if (dhcp_read(frame, length, hardware, &answer)) {
        take_answer(&answer);
    }

    return true;
}

static uint64_t earlier(uint64_t one, uint64_t other)
{
    return one < other ? one : other;
}

uint64_t address_serve(void)
{
    uint64_t now = client->now();

    if (now >= in_use.terms.ends_at) {
        lose();
        if (lease == LeaseBound || lease == LeaseRenewing || lease == LeaseRebinding) {
            search(0);
        }
    }
    if (now >= ask_at) {
        go_on_asking(now);
    }
    if (now >= probe_at) {
        go_on_probing(now);
    }
    if (now >= announce_at) {
        send_arp(in_use.place.address, in_use.place.address);
        announcements--;
        announce_at = announcements != 0 ? now + ANNOUNCEMENTS_APART : NEVER;
    }

    return earlier(earlier(ask_at, probe_at), earlier(announce_at, in_use.terms.ends_at));
}

/* What goes with an address, as it was typed in. */
static bool read_company(const NetConfiguration *from, Place *out)
{
    memset(out, 0, sizeof(*out));
    for (uint32_t i = 0; i < NET_NAME_SERVERS; i++) {
        if (!read_ipv4(&from->name_servers[i], &out->name_servers[i])) {
            return false;
        }
    }
    read_domain(from->domain, out->domain);

    return read_ipv4(&from->gateway, &out->gateway);
}

static bool read_typed(const NetConfiguration *from, Place *out)
{
    if (!read_company(from, out)) {
        return false;
    }
    out->from = NET_FROM_FIXED;
    out->prefix = from->prefix;

    return out->prefix != 0 && out->prefix <= 32U && read_ipv4(&from->address, &out->address) &&
           is_host(out->address, out->prefix) &&
           (out->gateway == 0 || is_gateway(out->gateway, out));
}

/* A gateway that was typed in for another network than the lease's leads nowhere. */
static void prefer_typed(Place *place)
{
    const Place *company = &typed.place;

    if (is_gateway(company->gateway, place)) {
        place->gateway = company->gateway;
    }
    if (company->name_servers[0] != 0) {
        memcpy(place->name_servers, company->name_servers, sizeof(place->name_servers));
    }
    if (company->domain[0] != '\0') {
        memcpy(place->domain, company->domain, sizeof(place->domain));
    }
}

static bool read_wanted(uint32_t from, const NetConfiguration *to, Place *out)
{
    switch (from) {
    case NET_FROM_FIXED:
        return read_typed(to, out);
    case NET_FROM_LEASE:
        return read_company(to, out);
    default:
        return true;
    }
}

uint32_t address_configure(uint32_t from, const NetConfiguration *to)
{
    Holding given = nothing;

    if (from > NET_FROM_LEASE) {
        return NET_ERROR_NOT_SUPPORTED;
    }
    if (!read_wanted(from, to, &given.place)) {
        return NET_ERROR_INVALID;
    }

    bool same = memcmp(&typed.place, &given.place, sizeof(given.place)) == 0;

    wanted_from = from;
    typed = given;
    if (from != NET_FROM_LEASE || in_use.place.from == NET_FROM_FIXED) {
        if (link && in_use.place.from == NET_FROM_LEASE) {
            give_back();
        }
        lose();
    } else if (in_use.place.from == NET_FROM_LEASE && !same) {
        client->changed();
    }
    begin();

    return 0;
}

uint32_t address_in_use(NetConfiguration *out)
{
    Place place = in_use.place;

    if (place.from == NET_FROM_LEASE) {
        prefer_typed(&place);
    }
    memset(out, 0, sizeof(*out));
    out->address = ipv4(place.address);
    out->prefix = place.prefix;
    out->gateway = ipv4(place.gateway);
    for (uint32_t i = 0; i < NET_NAME_SERVERS; i++) {
        out->name_servers[i] = ipv4(place.name_servers[i]);
    }
    memcpy(out->domain, place.domain, sizeof(out->domain));

    return place.from;
}

void address_lent(NetAddress *lender, uint32_t *past, uint32_t *left)
{
    const Terms *terms = &in_use.terms;
    uint64_t now = client->now();

    *lender = ipv4(terms->server);
    *past = 0;
    *left = 0;
    if (in_use.place.from == NET_FROM_LEASE) {
        *past = whole_seconds(now - terms->lent_at);
        *left =
            terms->seconds == UINT32_MAX ? NET_LENT_FOR_EVER : whole_seconds(terms->ends_at - now);
    }
}

bool address_sought(void)
{
    return lease != LeaseNone || candidate.place.from != NET_FROM_NOWHERE;
}

bool address_asking(void)
{
    return (lease >= LeaseSelecting && lease <= LeaseProbing) ||
           candidate.place.from != NET_FROM_NOWHERE;
}

bool address_was_taken(void)
{
    return typed_taken;
}
