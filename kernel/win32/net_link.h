/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NET_LINK_H_
#define _NET_LINK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

/*
 * The kernel's end of the region it shares with the network process
 * (forever95/net_protocol.h, ADR-702): the room a request takes there, the
 * requests written, the answers and the events read. Nothing here waits or
 * wakes anybody, which is net_client.c's.
 *
 * What the process writes is trusted for nothing: each value is read once, and
 * no answer reaches past what its request gave it.
 */

/* A request's room: a slot, and the blocks of the data area for the bytes that go with it. */
typedef struct
{
    bool taken;
    bool asked;
    uint8_t first_block;
    uint8_t blocks;
    uint32_t length;
    /* What was asked, whatever the slot says by now. */
    uint32_t op;
} NetLinkRoom;

typedef struct
{
    NetRegion *region;
    /* The process serves the region: requests can be asked. */
    bool served;
    uint32_t sequence;
    /* The events taken so far, which the region's own count only tells the process. */
    uint32_t events_taken;
    /* One for each slot. */
    NetLinkRoom rooms[NET_SLOTS];
} NetLink;

/* What a request says, but for its bytes. */
typedef struct
{
    uint32_t op;
    uint32_t socket;
    uint32_t arguments[NET_ARGUMENTS];
    NetAddress address;
} NetRequest;

typedef struct
{
    /* A NET_ERROR_*, or 0. */
    uint32_t error;
    uint32_t results[NET_RESULTS];
    NetAddress address;
    NetReport report;
} NetAnswer;

typedef enum
{
    NetLinkNotYet,
    NetLinkServed,
    /* It is laid out as another version of the protocol has it. */
    NetLinkForeign
} net_link_served_t;

void net_link_start(NetLink *link, NetRegion *region);

/**
 * @brief Whether the process serves the region by now
 */
net_link_served_t net_link_look(NetLink *link);

/**
 * @brief Take the room for a request with some bytes beside it
 *
 * @param bytes At most NET_AREA_SIZE
 * @param[out] room_out Its number
 * @return false when there is none now
 */
bool net_link_take(NetLink *link, uint32_t bytes, uint32_t *room_out);

/**
 * @brief Where a room's bytes are, which its request or its answer has
 */
uint8_t *net_link_bytes(const NetLink *link, uint32_t room);

/**
 * @brief Write a request into its room, for the process to see at its next notification
 */
void net_link_ask(NetLink *link, uint32_t room, const NetRequest *request);

/**
 * @brief Whether a room's request was asked and has its answer
 */
bool net_link_answered(const NetLink *link, uint32_t room);

/**
 * @brief Read the answer there is
 *
 * How many bytes it says that went or came is no more than its room has.
 */
void net_link_read(const NetLink *link, uint32_t room, NetAnswer *answer);

/**
 * @brief Give a room back, answered or never asked
 */
void net_link_give(NetLink *link, uint32_t room);

/**
 * @brief Take the oldest event
 *
 * @return false when there is none
 */
bool net_link_next_event(NetLink *link, NetEvent *event);

/**
 * @brief Whether the process waits for places for events, of which there are some now
 *
 * It is told of them by a notification, and does not wait any more.
 */
bool net_link_events_awaited(NetLink *link);

/**
 * @brief Take a report of a state for the newest, unless a newer one came before it
 *
 * @return Whether it was the newest
 */
bool net_link_learn(NetReport *known, const NetReport *report);

#ifdef __cplusplus
}
#endif

#endif /* _NET_LINK_H_ */
