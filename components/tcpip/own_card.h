/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _OWN_CARD_H_
#define _OWN_CARD_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Cards of their own for programs that bring a network's upper parts with them
 * (ADR-718), as DOS programs do: whole frames, by a hardware address that no
 * other machine has. The machine's own card, its stack and these are the ends
 * of a switch: a frame goes to the one whose address it has, to every one when
 * it is to all or to a group, and out by the card when it is for somebody
 * else. It runs in the stack's main function.
 */

#include <stdbool.h>
#include <stdint.h>

#define OWN_CARD_ADDRESS_SIZE 6U

typedef struct OwnCard OwnCard;

typedef struct
{
    /* A frame for other machines, and one for this machine's stack. */
    void (*to_card)(const uint8_t *frame, uint32_t length);
    void (*to_stack)(const uint8_t *frame, uint32_t length);
    /* Something came for the owner of one, which had nothing. */
    void (*changed)(void *owner);
    /* The first was opened, or the last closed: whether the card is to take all frames. */
    void (*wanted)(bool all);
} OwnCardClient;

/**
 * @brief Begin, with the machine's own address, from which the others are made
 */
void own_cards_start(const uint8_t address[OWN_CARD_ADDRESS_SIZE], const OwnCardClient *client);

/**
 * @brief One more card, the lowest that nobody has: so the first is the same each time
 *
 * @return 0, or NET_ERROR_NO_BUFFERS
 */
uint32_t own_card_open(void *owner, OwnCard **out);

void own_card_close(OwnCard *own);

const uint8_t *own_card_address(const OwnCard *own);

/**
 * @brief A frame the machine's card has taken
 *
 * @return Whether the stack is to have it too
 */
bool own_cards_from_card(const uint8_t *frame, uint32_t length);

/**
 * @brief A frame of the stack's, which goes out by the card whatever is said here
 */
void own_cards_from_stack(const uint8_t *frame, uint32_t length);

/**
 * @brief Send one
 *
 * @return 0, or NET_ERROR_MESSAGE_SIZE for one that no Ethernet carries
 */
uint32_t own_card_send(OwnCard *own, const uint8_t *frame, uint32_t length);

/**
 * @brief How long the frame is that waits longest, 0 while there is none
 */
uint32_t own_card_waiting(const OwnCard *own);

/**
 * @brief Take it, as much as there is room for
 *
 * @return How long it was, 0 for none
 */
uint32_t own_card_receive(OwnCard *own, uint8_t *to, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _OWN_CARD_H_ */
