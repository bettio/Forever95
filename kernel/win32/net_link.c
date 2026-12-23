/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "net_link.h"

#include "libk.h"
#include "sddf/util/fence.h"

void net_link_start(NetLink *link, NetRegion *region)
{
    memset(link, 0, sizeof(*link));
    link->region = region;
}

net_link_served_t net_link_look(NetLink *link)
{
    const volatile NetRegionHead *head = &link->region->head;

    if (link->served) {
        return NetLinkServed;
    }
    if (head->magic != NET_REGION_MAGIC) {
        return NetLinkNotYet;
    }
    THREAD_MEMORY_ACQUIRE();
    if (head->version != NET_REGION_VERSION) {
        return NetLinkForeign;
    }
    link->served = true;

    return NetLinkServed;
}

static bool block_taken(const NetLink *link, uint32_t block)
{
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        const NetLinkRoom *room = &link->rooms[i];

        if (room->taken && block >= room->first_block &&
            block < (uint32_t) room->first_block + room->blocks) {
            return true;
        }
    }

    return false;
}

/* The first of so many blocks in a row that are free, or NET_BLOCKS for none. */
static uint32_t find_blocks(const NetLink *link, uint32_t count)
{
    uint32_t in_a_row = 0;

    for (uint32_t block = 0; block < NET_BLOCKS && in_a_row < count; block++) {
        in_a_row = block_taken(link, block) ? 0 : in_a_row + 1U;
        if (in_a_row == count) {
            return block + 1U - count;
        }
    }

    return count == 0 ? 0 : NET_BLOCKS;
}

bool net_link_take(NetLink *link, uint32_t bytes, uint32_t *room_out)
{
    uint32_t blocks = (bytes + NET_BLOCK_SIZE - 1U) / NET_BLOCK_SIZE;
    uint32_t first = find_blocks(link, blocks);

    if (first == NET_BLOCKS) {
        return false;
    }
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        if (!link->rooms[i].taken) {
            link->rooms[i] = (NetLinkRoom) {.taken = true,
                                            .first_block = (uint8_t) first,
                                            .blocks = (uint8_t) blocks,
                                            .length = bytes};
            *room_out = i;
            return true;
        }
    }

    return false;
}

uint8_t *net_link_bytes(const NetLink *link, uint32_t room)
{
    return link->region->data + link->rooms[room].first_block * NET_BLOCK_SIZE;
}

void net_link_ask(NetLink *link, uint32_t room, const NetRequest *request)
{
    NetSlot *slot = &link->region->head.slot[room];
    NetLinkRoom *own = &link->rooms[room];

    memset(slot, 0, sizeof(*slot));
    slot->sequence = ++link->sequence;
    slot->op = request->op;
    slot->socket = request->socket;
    memcpy(slot->arguments, request->arguments, sizeof(slot->arguments));
    slot->address = request->address;
    slot->data_offset = own->first_block * NET_BLOCK_SIZE;
    slot->data_length = own->length;
    own->op = request->op;
    own->asked = true;
    THREAD_MEMORY_RELEASE();
    slot->state = NET_SLOT_ASKED;
}

bool net_link_answered(const NetLink *link, uint32_t room)
{
    const volatile NetSlot *slot = &link->region->head.slot[room];

    return link->rooms[room].taken && link->rooms[room].asked && slot->state == NET_SLOT_ANSWERED;
}

void net_link_read(const NetLink *link, uint32_t room, NetAnswer *answer)
{
    const NetSlot slot = *(const volatile NetSlot *) &link->region->head.slot[room];
    const NetLinkRoom *own = &link->rooms[room];

    answer->error = slot.error;
    memcpy(answer->results, slot.results, sizeof(answer->results));
    answer->address = slot.address;
    answer->report = slot.report;
    if (answer->address.length > NET_ADDRESS_MAX) {
        memset(&answer->address, 0, sizeof(answer->address));
    }
    if ((own->op == NET_OP_SEND || own->op == NET_OP_RECEIVE || own->op == NET_OP_STATUS) &&
        answer->results[0] > own->length) {
        answer->results[0] = own->length;
    }
}

void net_link_give(NetLink *link, uint32_t room)
{
    link->rooms[room].taken = false;
    link->rooms[room].asked = false;
    link->region->head.slot[room].state = NET_SLOT_FREE;
}

bool net_link_next_event(NetLink *link, NetEvent *event)
{
    volatile NetRegionHead *head = &link->region->head;
    uint32_t waiting = head->event_tail - link->events_taken;

    if (waiting == 0) {
        return false;
    }
    THREAD_MEMORY_ACQUIRE();
    /* More than there are places for were never written: the last ones may have been. */
    if (waiting > NET_EVENTS) {
        link->events_taken += waiting - NET_EVENTS;
    }
    *event = link->region->head.event[link->events_taken % NET_EVENTS];
    THREAD_MEMORY_RELEASE();
    link->events_taken++;
    head->event_head = link->events_taken;

    return true;
}

bool net_link_events_awaited(NetLink *link)
{
    volatile NetRegionHead *head = &link->region->head;

    if (head->events_wait == 0) {
        return false;
    }
    head->events_wait = 0;

    return true;
}

bool net_link_learn(NetReport *known, const NetReport *report)
{
    if (report->stamp == 0 || !net_stamp_newer(report->stamp, known->stamp)) {
        return false;
    }
    *known = *report;

    return true;
}
