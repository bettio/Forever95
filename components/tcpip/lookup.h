/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _LOOKUP_H_
#define _LOOKUP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * One question for the network's name servers (RFC 1034 and 1035, ADR-701): the
 * addresses of a name, or the name of an address. What comes back is read by
 * NetBSD's own code. Neither the stack nor a clock is known here: whoever has
 * the question sends it where and when this says, and hands over what comes.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

/* A question's message: its head, the longest name, its type and its class. */
#define LOOKUP_MESSAGE_SIZE 271U

/* The largest answer: servers send no more than this in a datagram unless they are asked to. */
#define LOOKUP_ANSWER_SIZE 512U

typedef struct
{
    uint8_t message[LOOKUP_MESSAGE_SIZE];
    uint32_t message_length;
    uint32_t wanted;
    NetAddress servers[NET_NAME_SERVERS];
    uint32_t servers_count;
    /* A bit for each server that has said that it cannot answer. */
    uint32_t refused;
    uint32_t asked;
    uint64_t ask_at;
    bool over;
    uint32_t error;
    NetFound found;
} Lookup;

/**
 * @brief Begin to look for the addresses of a name
 *
 * A name without a dot gets the network's domain behind it, one with a dot at
 * its end is whole as it is.
 *
 * @param network Whose name servers are asked, and whose domain it is
 * @param number What marks the question's answers, which nobody is to foresee
 * @return 0 or a NET_ERROR_* for what cannot be asked
 */
uint32_t lookup_begin_name(Lookup *lookup, const char *name, uint32_t length,
                           const NetConfiguration *network, uint16_t number);

/**
 * @brief Begin to look for the name of an address
 */
uint32_t lookup_begin_address(Lookup *lookup, const NetAddress *address,
                              const NetConfiguration *network, uint16_t number);

/**
 * @brief Whether the message is to be sent now, and where to
 *
 * It ends the lookup when all have been asked for long enough.
 */
bool lookup_ask(Lookup *lookup, uint64_t now, NetAddress *to);

/**
 * @brief When lookup_ask() wants to be called again: UINT64_MAX once it is over
 */
uint64_t lookup_due(const Lookup *lookup);

/**
 * @brief Take a datagram that came for the lookup, whatever is in it and whoever sent it
 */
void lookup_answer(Lookup *lookup, const NetAddress *from, const uint8_t *bytes, uint32_t length,
                   uint64_t now);

/**
 * @brief The message could not be sent: no way leads to that server
 */
void lookup_unreachable(Lookup *lookup, const NetAddress *to, uint64_t now);

#ifdef __cplusplus
}
#endif

#endif /* _LOOKUP_H_ */
