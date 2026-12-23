/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * The kernel's end of the network process's region (ADR-702): from when on it
 * is served, the slots and blocks requests get, what a request and its answer
 * say on either side, the events in their order past the ring's end, and a
 * process whose every word is wrong.
 */

#include "host_test.h"

#include <string.h>

#include "net_link.h"

static NetRegion region;
static NetLink link;

static void start(void)
{
    memset(&region, 0xEE, sizeof(region));
    memset(&region.head, 0, sizeof(region.head));
    net_link_start(&link, &region);
    region.head.version = NET_REGION_VERSION;
    region.head.magic = NET_REGION_MAGIC;
    net_link_look(&link);
}

static void check_served(void)
{
    memset(&region, 0, sizeof(region));
    net_link_start(&link, &region);
    host_expect("not served before its magic", net_link_look(&link) == NetLinkNotYet);
    region.head.magic = NET_REGION_MAGIC;
    region.head.version = NET_REGION_VERSION + 1U;
    host_expect("another protocol", net_link_look(&link) == NetLinkForeign && !link.served);
    region.head.version = NET_REGION_VERSION;
    host_expect("served", net_link_look(&link) == NetLinkServed && link.served);
    region.head.magic = 0;
    host_expect("once and for all", net_link_look(&link) == NetLinkServed);
}

static uint32_t take(uint32_t bytes)
{
    uint32_t room = 0xFFU;

    return net_link_take(&link, bytes, &room) ? room : 0xFFU;
}

static uint32_t offset_of(uint32_t room)
{
    return (uint32_t) (net_link_bytes(&link, room) - region.data);
}

static void check_slots(void)
{
    start();
    for (uint32_t i = 0; i < NET_SLOTS; i++) {
        host_expect_u32("a room of its own for each", take(0), i);
    }
    host_expect_u32("and no more", take(0), 0xFFU);
    net_link_give(&link, 5);
    host_expect_u32("one given back is the next", take(0), 5);
}

static void check_blocks(void)
{
    start();

    uint32_t first = take(1);
    uint32_t second = take(NET_BLOCK_SIZE + 1U);
    uint32_t third = take(NET_BLOCK_SIZE);

    host_expect_u32("the first block", offset_of(first), 0);
    host_expect_u32("two after it", offset_of(second), NET_BLOCK_SIZE);
    host_expect_u32("and one after those", offset_of(third), 3U * NET_BLOCK_SIZE);
    host_expect_u32("not five where four are left", take(4U * NET_BLOCK_SIZE + 1U), 0xFFU);
    net_link_give(&link, second);
    host_expect_u32("nor in two pieces", take(5U * NET_BLOCK_SIZE), 0xFFU);
    host_expect_u32("but four", offset_of(take(4U * NET_BLOCK_SIZE)), 4U * NET_BLOCK_SIZE);
    host_expect_u32("and two where two were", offset_of(take(2U * NET_BLOCK_SIZE)), NET_BLOCK_SIZE);
    host_expect_u32("nothing for a byte", take(1), 0xFFU);
    host_expect("a room without bytes", take(0) != 0xFFU);

    start();
    host_expect_u32("all of it", offset_of(take(NET_AREA_SIZE)), 0);
    host_expect_u32("which leaves none", take(1), 0xFFU);
    start();
    host_expect_u32("and never more", take(NET_AREA_SIZE + 1U), 0xFFU);
}

static void check_requests(void)
{
    NetRequest request = {.op = NET_OP_RECEIVE,
                          .socket = 0x10007U,
                          .arguments = {1, 2, 3, 4},
                          .address = {.family = NET_FAMILY_IPV4, .length = 4, .port = 80}};
    NetAnswer answer;

    start();
    (void) take(NET_BLOCK_SIZE);

    uint32_t room = take(100);
    NetSlot *slot = &region.head.slot[room];

    host_expect("nothing asked, nothing answered", !net_link_answered(&link, room));
    slot->state = NET_SLOT_ANSWERED;
    host_expect("whatever the slot says", !net_link_answered(&link, room));
    net_link_ask(&link, room, &request);
    host_expect_u32("asked", slot->state, NET_SLOT_ASKED);
    host_expect_u32("the first", slot->sequence, 1);
    host_expect("what for", slot->op == NET_OP_RECEIVE && slot->socket == 0x10007U);
    host_expect("with what", memcmp(slot->arguments, request.arguments, 16) == 0 &&
                                 memcmp(&slot->address, &request.address, 24) == 0);
    host_expect("and room for how much",
                slot->data_offset == NET_BLOCK_SIZE && slot->data_length == 100);
    host_expect("not answered yet", !net_link_answered(&link, room));

    slot->error = NET_ERROR_RESET;
    slot->results[0] = 99;
    slot->results[1] = NET_FLAG_TRUNCATED;
    slot->address.port = 81;
    slot->report = (NetReport) {5, NET_STATE_READABLE, 0, 7};
    slot->state = NET_SLOT_ANSWERED;
    host_expect("answered", net_link_answered(&link, room));
    net_link_read(&link, room, &answer);
    host_expect_u32("its error", answer.error, NET_ERROR_RESET);
    host_expect("its results", answer.results[0] == 99 && answer.results[1] == NET_FLAG_TRUNCATED);
    host_expect("its address", answer.address.port == 81 && answer.address.length == 4);
    host_expect("its report", memcmp(&answer.report, &slot->report, sizeof(NetReport)) == 0);
    net_link_give(&link, room);
    host_expect("a room given back is free",
                slot->state == NET_SLOT_FREE && !net_link_answered(&link, room));

    room = take(0);
    net_link_ask(&link, room, &request);
    host_expect_u32("the second", region.head.slot[room].sequence, 2);
}

/* How many bytes went or came, the only number of an answer's that the kernel goes by. */
static void check_lies(void)
{
    static const struct
    {
        uint32_t op;
        uint32_t told;
        uint32_t taken;
    } counts[] = {{NET_OP_RECEIVE, 101, 100},        {NET_OP_SEND, 0xFFFFFFFFU, 100},
                  {NET_OP_STATUS, 200, 100},         {NET_OP_RECEIVE, 100, 100},
                  {NET_OP_OPEN, 0x10010U, 0x10010U}, {NET_OP_LOOK_UP, 0x10010U, 0x10010U}};
    NetAnswer answer;

    for (uint32_t i = 0; i < sizeof(counts) / sizeof(counts[0]); i++) {
        NetRequest request = {.op = counts[i].op};

        start();

        uint32_t room = take(100);
        NetSlot *slot = &region.head.slot[room];

        net_link_ask(&link, room, &request);
        slot->op = NET_OP_OPEN;
        slot->data_length = 0xFFFFFFFFU;
        slot->results[0] = counts[i].told;
        slot->address = (NetAddress) {.family = 2, .length = NET_ADDRESS_MAX + 1U, .port = 9};
        slot->state = NET_SLOT_ANSWERED;
        net_link_read(&link, room, &answer);
        host_expect_u32("no more bytes than there is room for", answer.results[0], counts[i].taken);
        host_expect("an address that is too long is none", answer.address.family == 0 &&
                                                               answer.address.length == 0 &&
                                                               answer.address.port == 0);
    }
}

static void tell(uint32_t owner)
{
    region.head.event[region.head.event_tail % NET_EVENTS] = (NetEvent) {.owner = owner};
    region.head.event_tail++;
}

static void check_events(void)
{
    NetEvent event;
    bool right = true;

    start();
    host_expect("none at first", !net_link_next_event(&link, &event));
    for (uint32_t i = 0; i < 3U * NET_EVENTS; i += 5U) {
        for (uint32_t j = 0; j < 5U; j++) {
            tell(i + j);
        }
        for (uint32_t j = 0; j < 5U; j++) {
            right = net_link_next_event(&link, &event) && event.owner == i + j &&
                    region.head.event_head == i + j + 1U && right;
        }
        right = !net_link_next_event(&link, &event) && right;
    }
    host_expect("each once and in order, round and round", right);

    region.head.event_head = 0;
    tell(1000);
    host_expect("the kernel counts for itself", net_link_next_event(&link, &event) &&
                                                    event.owner == 1000 &&
                                                    !net_link_next_event(&link, &event));

    uint32_t taken = 0;

    region.head.event_tail += 0x80000000U;
    while (taken < 2U * NET_EVENTS && net_link_next_event(&link, &event)) {
        taken++;
    }
    host_expect_u32("a tail that ran away brings one round", taken, NET_EVENTS);
    host_expect("and the head has caught it", region.head.event_head == region.head.event_tail);

    host_expect("nobody waits for places", !net_link_events_awaited(&link));
    region.head.events_wait = 7;
    host_expect("somebody does", net_link_events_awaited(&link));
    host_expect("told once", region.head.events_wait == 0 && !net_link_events_awaited(&link));
}

static void check_reports(void)
{
    NetReport known = {0};

    host_expect("a report without a stamp is none",
                !net_link_learn(&known, &(NetReport) {0, 1, 0, 0}) && known.state == 0);
    host_expect("the first counts",
                net_link_learn(&known, &(NetReport) {10, 2, 0, 0}) && known.state == 2);
    host_expect("an older one does not",
                !net_link_learn(&known, &(NetReport) {9, 3, 0, 0}) && known.state == 2);
    host_expect("nor the same again", !net_link_learn(&known, &(NetReport) {10, 4, 0, 0}));
    host_expect("a newer one does", net_link_learn(&known, &(NetReport) {11, 5, 6, 7}) &&
                                        known.state == 5 && known.error == 6 && known.waiting == 7);
    known.stamp = 0xFFFFFFFEU;
    host_expect("past the stamps' end too",
                net_link_learn(&known, &(NetReport) {3, 8, 0, 0}) && known.state == 8);
}

void test_net_link(void)
{
    check_served();
    check_slots();
    check_blocks();
    check_requests();
    check_lies();
    check_events();
    check_reports();
}
