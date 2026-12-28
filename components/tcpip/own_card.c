/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "own_card.h"

#include <stddef.h>
#include <string.h>

#include "forever95/net_info.h"
#include "forever95/net_terms.h"
#include "stack.h"

/* The first byte of an address: it is a group's, or everybody's; or it was given by nobody. */
#define TO_MANY 0x01U
#define LOCALLY_MADE 0x02U
/* What sets these apart from the machine's own, which may be a locally made one too. */
#define OWN_KIND 0x95U

/* As many as a card's own memory would hold; the ones after them are lost, as there. */
#define OWN_CARD_KEPT 32U

typedef struct Kept
{
    struct Kept *next;
    uint32_t length;
    uint8_t bytes[];
} Kept;

struct OwnCard
{
    OwnCard *next;
    void *owner;
    uint8_t number;
    uint8_t address[OWN_CARD_ADDRESS_SIZE];
    Kept *first;
    uint32_t kept;
};

static const OwnCardClient *client;
static uint8_t machine[OWN_CARD_ADDRESS_SIZE];
static OwnCard *all;

void own_cards_start(const uint8_t address[OWN_CARD_ADDRESS_SIZE], const OwnCardClient *of)
{
    client = of;
    memcpy(machine, address, sizeof(machine));
    all = NULL;
}

static bool is_taken(uint32_t number)
{
    for (const OwnCard *one = all; one != NULL; one = one->next) {
        if (one->number == number) {
            return true;
        }
    }

    return false;
}

uint32_t own_card_open(void *owner, OwnCard **out)
{
    OwnCard *made = stack_take(sizeof(*made));
    uint32_t number = 0;

    if (made == NULL) {
        return NET_ERROR_NO_BUFFERS;
    }
    while (is_taken(number)) {
        number++;
    }
    if (number > UINT8_MAX) {
        stack_give(made);
        return NET_ERROR_NO_BUFFERS;
    }
    *made = (OwnCard) {.next = all, .owner = owner, .number = (uint8_t) number};
    /* The machine's, but for the first byte, which says that it is nobody's, and the second and
     * third, which say whose it is. */
    memcpy(made->address, machine, sizeof(machine));
    made->address[0] = LOCALLY_MADE;
    made->address[1] = OWN_KIND;
    made->address[2] = (uint8_t) number;
    if (all == NULL) {
        client->wanted(true);
    }
    all = made;
    *out = made;

    return 0;
}

void own_card_close(OwnCard *own)
{
    OwnCard **at = &all;

    while (*at != own) {
        at = &(*at)->next;
    }
    *at = own->next;
    while (own->first != NULL) {
        Kept *kept = own->first;

        own->first = kept->next;
        stack_give(kept);
    }
    stack_give(own);
    if (all == NULL) {
        client->wanted(false);
    }
}

const uint8_t *own_card_address(const OwnCard *own)
{
    return own->address;
}

static bool is_for(const uint8_t *frame, const uint8_t address[OWN_CARD_ADDRESS_SIZE])
{
    return memcmp(frame, address, OWN_CARD_ADDRESS_SIZE) == 0;
}

static void keep(OwnCard *own, const uint8_t *frame, uint32_t length)
{
    Kept **last = &own->first;
    Kept *kept = own->kept < OWN_CARD_KEPT ? stack_take(sizeof(*kept) + length) : NULL;

    if (kept == NULL) {
        return;
    }
    kept->next = NULL;
    kept->length = length;
    memcpy(kept->bytes, frame, length);
    while (*last != NULL) {
        last = &(*last)->next;
    }
    *last = kept;
    if (own->kept++ == 0) {
        client->changed(own->owner);
    }
}

/* To each that is to have it but the one it is from; whether one of them alone was meant. */
static bool hand_round(const uint8_t *frame, uint32_t length, const OwnCard *from)
{
    bool to_many = (frame[0] & TO_MANY) != 0;

    for (OwnCard *one = all; one != NULL; one = one->next) {
        if (one != from && (to_many || is_for(frame, one->address))) {
            keep(one, frame, length);
            if (!to_many) {
                return true;
            }
        }
    }

    return false;
}

bool own_cards_from_card(const uint8_t *frame, uint32_t length)
{
    if (all == NULL || length < NET_FRAME_HEADER) {
        return true;
    }

    return !hand_round(frame, length, NULL) &&
           ((frame[0] & TO_MANY) != 0 || is_for(frame, machine));
}

void own_cards_from_stack(const uint8_t *frame, uint32_t length)
{
    if (all != NULL && length >= NET_FRAME_HEADER) {
        (void) hand_round(frame, length, NULL);
    }
}

uint32_t own_card_send(OwnCard *own, const uint8_t *frame, uint32_t length)
{
    if (length < NET_FRAME_HEADER || length > NET_FRAME_MAX) {
        return NET_ERROR_MESSAGE_SIZE;
    }
    if (hand_round(frame, length, own)) {
        return 0;
    }
    if ((frame[0] & TO_MANY) != 0 || is_for(frame, machine)) {
        client->to_stack(frame, length);
    }
    if (!is_for(frame, machine)) {
        client->to_card(frame, length);
    }

    return 0;
}

uint32_t own_card_waiting(const OwnCard *own)
{
    return own->first != NULL ? own->first->length : 0;
}

uint32_t own_card_receive(OwnCard *own, uint8_t *to, uint32_t size)
{
    Kept *kept = own->first;
    uint32_t length = own_card_waiting(own);

    if (kept != NULL) {
        memcpy(to, kept->bytes, length < size ? length : size);
        own->first = kept->next;
        own->kept--;
        stack_give(kept);
    }

    return length;
}
