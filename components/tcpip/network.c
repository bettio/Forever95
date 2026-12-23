/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "network.h"

#include <stddef.h>
#include <string.h>

#include "netbsd/host.h"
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

static void say_address(void)
{
    const NetConfiguration *now = &status.now;
    char line[LINE_SIZE];
    uint32_t at = put_text(line, 0, "address ");

    if (now->address.family == 0) {
        host_say("no address");
        return;
    }
    at = put_address(line, at, &now->address);
    at = put_text(line, at, "/");
    at = put_number(line, at, now->prefix);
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

static void received(const uint8_t *frame, uint32_t length)
{
    status.frames_received++;
    if (!stack_card_receive(card, frame, length)) {
        status.frames_lost++;
    }
}

static void link_changed(bool there)
{
    link = there;
    host_say(there ? "link up" : "link down");
    stack_card_link(card, there);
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
    (void) in;
    status.frames_sent++;
    card_send(length);
}

void network_start(const CardRegions *regions, const NetworkClient *of)
{
    static CardClient card_client = {received, link_changed, places_again, NULL};
    static const StackCardDriver driver = {place, send};

    client = of;
    card = NULL;
    link = false;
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
}

bool network_serve(void)
{
    return card != NULL && card_serve();
}

bool network_connected(void)
{
    return link && status.now.address.family != 0;
}

void network_status(NetStatus *out)
{
    status.link = link;
    status.driver_starts = card != NULL ? info->starts : 0;
    *out = status;
}

uint32_t network_configure(uint32_t from, const NetConfiguration *to)
{
    if (card == NULL) {
        return NET_ERROR_DOWN;
    }
    if (from > NET_FROM_FIXED) {
        return NET_ERROR_NOT_SUPPORTED;
    }

    StackAddress address = {to->address, to->prefix, to->gateway};
    uint32_t error = stack_card_set_address(card, from == NET_FROM_FIXED ? &address : NULL);

    status.from = NET_FROM_NOWHERE;
    memset(&status.now, 0, sizeof(status.now));
    if (error == 0 && from == NET_FROM_FIXED) {
        status.from = from;
        status.now = *to;
    }
    say_address();
    client->changed();

    return error;
}
