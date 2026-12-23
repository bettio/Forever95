/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "names.h"

#include <stddef.h>

#include "lookup.h"
#include "netbsd/host.h"
#include "network.h"
#include "stack.h"

struct NameLookup
{
    Lookup lookup;
    /* NULL once it is over. */
    StackSocket *socket;
    void *owner;
    NameLookup *next;
};

static NameLookup *first;
static void (*tell)(void *owner);

void names_start(void (*changed)(void *owner))
{
    first = NULL;
    tell = changed;
}

static uint32_t look_up(const char *name, uint32_t length, const NetAddress *address, void *owner,
                        NameLookup **out)
{
    NameLookup *made = stack_take(sizeof(*made));
    NetStatus status;
    uint16_t number;

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }
    network_status(&status);
    host_random(&number, sizeof(number));
    made->socket = NULL;
    made->owner = owner;

    uint32_t error = address != NULL
                         ? lookup_begin_address(&made->lookup, address, &status.now, number)
                         : lookup_begin_name(&made->lookup, name, length, &status.now, number);

    if (error == 0 && !made->lookup.over) {
        /* Nobody owns it: that something came only wakes main, which looks at them all. */
        error = stack_open(NET_FAMILY_IPV4, NET_KIND_DATAGRAM, 0, NULL, &made->socket);
    }
    if (error != 0) {
        stack_give(made);
        return error;
    }
    made->next = first;
    first = made;
    *out = made;
    /* The question is due at once. */
    stack_wake();

    return 0;
}

uint32_t names_look_up(const char *name, uint32_t length, void *owner, NameLookup **out)
{
    return look_up(name, length, NULL, owner, out);
}

uint32_t names_look_up_address(const NetAddress *address, void *owner, NameLookup **out)
{
    return look_up(NULL, 0, address, owner, out);
}

bool names_over(const NameLookup *lookup, uint32_t *error)
{
    *error = lookup->lookup.error;

    return lookup->lookup.over;
}

const NetFound *names_found(const NameLookup *lookup)
{
    return &lookup->lookup.found;
}

static void close_socket(NameLookup *lookup)
{
    if (lookup->socket != NULL) {
        stack_close(lookup->socket, false);
        lookup->socket = NULL;
    }
}

void names_end(NameLookup *lookup)
{
    NameLookup **at = &first;

    while (*at != lookup) {
        at = &(*at)->next;
    }
    *at = lookup->next;
    close_socket(lookup);
    stack_give(lookup);
}

static void take_answers(NameLookup *lookup)
{
    /* One byte more than an answer has, so that a longer one shows. */
    static uint8_t bytes[LOOKUP_ANSWER_SIZE + 1U];
    NetAddress from;
    uint32_t flags = 0;
    uint32_t length;

    while (!lookup->lookup.over &&
           stack_receive(lookup->socket, bytes, sizeof(bytes), &flags, &from, &length) == 0) {
        lookup_answer(&lookup->lookup, &from, bytes, length, host_time());
        flags = 0;
    }
}

static void ask(NameLookup *lookup)
{
    NetAddress to;
    uint32_t sent;

    while (lookup_ask(&lookup->lookup, host_time(), &to)) {
        uint32_t error = stack_send(lookup->socket, lookup->lookup.message,
                                    lookup->lookup.message_length, 0, &to, &sent);

        if (error == NET_ERROR_UNREACHABLE || error == NET_ERROR_DOWN) {
            lookup_unreachable(&lookup->lookup, &to, host_time());
        }
    }
}

uint64_t names_serve(void)
{
    uint64_t due = UINT64_MAX;

    for (NameLookup *lookup = first; lookup != NULL; lookup = lookup->next) {
        if (lookup->socket == NULL) {
            continue;
        }
        take_answers(lookup);
        ask(lookup);
        if (lookup->lookup.over) {
            close_socket(lookup);
            tell(lookup->owner);
        } else if (lookup_due(&lookup->lookup) < due) {
            due = lookup_due(&lookup->lookup);
        }
    }

    return due;
}
