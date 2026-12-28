/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "network.h"

#include <stddef.h>
#include <string.h>

#include "address.h"
#include "netbsd/host.h"
#include "own_card.h"
#include "server.h"
#include "stack.h"

/* Room for a line of the log. */
#define LINE_SIZE 100U

static const NetInfo *info;
static const NetworkClient *client;
static StackCard *card;
static bool link;
static NetStatus status;

static uint32_t put_text(char *line, uint32_t at, const char *text)
{
    while (*text != '\0' && at < LINE_SIZE - 1U) {
        line[at++] = *text++;
    }
    line[at] = '\0';

    return at;
}

static uint32_t put_number(char *line, uint32_t at, uint32_t value)
{
    char digits[11];
    uint32_t first = sizeof(digits) - 1U;

    digits[first] = '\0';
    do {
        digits[--first] = (char) ('0' + value % 10U);
        value /= 10U;
    } while (value != 0);

    return put_text(line, at, digits + first);
}

static uint32_t put_address(char *line, uint32_t at, const NetAddress *address)
{
    for (uint32_t i = 0; i < address->length; i++) {
        at = put_text(line, at, i != 0 ? "." : "");
        at = put_number(line, at, address->bytes[i]);
    }

    return at;
}

static uint32_t put_hardware(char *line, uint32_t at, const uint8_t *address)
{
    static const char digits[] = "0123456789ABCDEF";

    for (uint32_t i = 0; i < NET_ADDRESS_SIZE; i++) {
        char byte[] = {digits[address[i] >> 4], digits[address[i] & 0xFU], '\0'};

        at = put_text(line, at, i != 0 ? ":" : "");
        at = put_text(line, at, byte);
    }

    return at;
}

static void say_address(void)
{
    static const char *const origins[] = {
        [NET_FROM_FIXED] = "",
        [NET_FROM_LEASE] = " by DHCP",
        [NET_FROM_ITSELF] = " of its own, as no server gives one",
    };
    const NetConfiguration *now = &status.now;
    char line[LINE_SIZE];
    uint32_t at = put_text(line, 0, "address ");

    if (status.from == NET_FROM_NOWHERE) {
        host_say("no address");
        return;
    }
    at = put_address(line, at, &now->address);
    at = put_text(line, at, "/");
    at = put_number(line, at, now->prefix);
    at = put_text(line, at, origins[status.from]);
    if (now->gateway.family != 0) {
        at = put_text(line, at, ", gateway ");
        at = put_address(line, at, &now->gateway);
    }
    if (now->name_servers[0].family != 0) {
        at = put_text(line, at, ", names from ");
        put_address(line, at, &now->name_servers[0]);
    }
    host_say(line);
}

/* What is for this machine itself. */
static void take_frame(const uint8_t *frame, uint32_t length)
{
    if (!address_frame(frame, length) && !stack_card_receive(card, frame, length)) {
        status.frames_lost++;
    }
}

static void received(const uint8_t *frame, uint32_t length)
{
    status.frames_received++;
    if (own_cards_from_card(frame, length)) {
        take_frame(frame, length);
    }
}

static void link_changed(bool there)
{
    link = there;
    host_say(there ? "link up" : "link down");
    address_link(there);
    client->changed();
}

static void places_again(void)
{
    stack_card_ready(card);
}

static uint8_t *place(void *owner)
{
    (void) owner;

    return card_place();
}

static void send(void *owner, uint8_t *in, uint32_t length)
{
    (void) owner;
    own_cards_from_stack(in, length);
    status.frames_sent++;
    card_send(length);
}

/* Which frames the card is to take beside this machine's own and everybody's. */
static uint32_t wanted;

static void want(uint32_t which, bool is_wanted)
{
    wanted = is_wanted ? wanted | which : wanted & ~which;
    card_want(wanted);
}

static void listen_to_groups(void *owner, bool listens)
{
    (void) owner;
    want(NET_WANTS_GROUPS, listens);
}

static void listen_to_all(bool all)
{
    want(NET_WANTS_ALL, all);
}

/* One of a program's card, which the switch has given its other ends already. */
static void send_out(const uint8_t *frame, uint32_t length)
{
    uint8_t *in = card_place();

    if (in != NULL) {
        memcpy(in, frame, length);
        status.frames_sent++;
        card_send(length);
    }
}

static void send_frame(const uint8_t *frame, uint32_t length)
{
    own_cards_from_stack(frame, length);
    send_out(frame, length);
}

static uint32_t random_below(uint32_t below)
{
    uint32_t number;

    host_random(&number, sizeof(number));

    return number % below;
}

/* What the stack has to know goes to it. Its connections stay when only the rest is new. */
static void address_changed(void)
{
    const NetConfiguration *now = &status.now;
    const StackAddress before = {now->address, now->prefix, now->gateway};

    status.from = address_in_use(&status.now);

    const StackAddress address = {now->address, now->prefix, now->gateway};

    if (memcmp(&before, &address, sizeof(before)) != 0) {
        uint32_t error =
            stack_card_set_address(card, status.from != NET_FROM_NOWHERE ? &address : NULL);

        if (error != 0) {
            host_say("the stack does not take the address");
            status.from = NET_FROM_NOWHERE;
            memset(&status.now, 0, sizeof(status.now));
        }
    }
    say_address();
    client->changed();
}

static void address_taken(const NetAddress *address, const uint8_t *hardware)
{
    char line[LINE_SIZE];
    uint32_t at = put_text(line, 0, "address ");

    at = put_address(line, at, address);
    at = put_text(line, at, " is in use by ");
    put_hardware(line, at, hardware);
    host_say(line);
}

void network_start(const CardRegions *regions, const NetworkClient *of)
{
    static CardClient card_client = {received, link_changed, places_again, NULL};
    static const StackCardDriver driver = {place, send, listen_to_groups};
    static const OwnCardClient own_card_client = {send_out, take_frame, server_changed,
                                                  listen_to_all};
    static const AddressClient address_client = {send_frame, host_time, random_below,
                                                 address_changed, address_taken};

    client = of;
    card = NULL;
    link = false;
    wanted = 0;
    memset(&status, 0, sizeof(status));
    if (regions == NULL) {
        return;
    }

    card_client.notify_driver = client->notify_driver;
    info = card_start(regions, &card_client);
    if (info == NULL || stack_card_open(info->address, &driver, NULL, &card) != 0) {
        card = NULL;
        host_say("no network card");
        return;
    }
    status.card = 1;
    memcpy(status.hardware_address, info->address, sizeof(status.hardware_address));
    own_cards_start(info->address, &own_card_client);
    address_start(info->address, &address_client);
}

uint64_t network_serve(void)
{
    if (card == NULL) {
        return UINT64_MAX;
    }

    bool more = card_serve();
    uint64_t until = address_serve();

    return more ? 0 : until;
}

bool network_has_card(void)
{
    return card != NULL;
}

uint32_t network_state(void)
{
    if (!link) {
        return NET_STATE_FAILED;
    }
    if (status.from != NET_FROM_NOWHERE) {
        return NET_STATE_CONNECTED;
    }

    return address_sought() ? NET_STATE_CONNECTING : NET_STATE_FAILED;
}

uint32_t network_error(void)
{
    return card != NULL && address_was_taken() ? NET_ERROR_IN_USE : 0;
}

void network_status(NetStatus *out)
{
    status.link = link;
    status.driver_starts = card != NULL ? info->starts : 0;
    if (card != NULL) {
        address_lent(&status.lender, &status.lent_for, &status.lent_left);
        status.asking = address_asking();
    }
    *out = status;
}

uint32_t network_configure(uint32_t from, const NetConfiguration *to)
{
    if (card == NULL) {
        return NET_ERROR_DOWN;
    }

    uint32_t error = address_configure(from, to);

    /* There is something to do now, whatever the last turn waits for. */
    stack_wake();

    return error;
}
