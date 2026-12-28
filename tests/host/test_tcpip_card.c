/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The network process's side of its card's driver (components/tcpip/card.c,
 * ADR-699), with a driver of the test's own at the rings' other end: one that
 * is slow, that is started again, and that says what it should not.
 */

#include "card.h"
#include "host_test.h"
#include "sddf/network/queue.h"

#include <string.h>

/* Where the card would find the regions, nothing to do with where they are here. */
#define RX_PHYSICAL 0x00300000U
#define TX_PHYSICAL 0x00400000U

static _Alignas(16) uint8_t shared[NET_SHARED_SIZE];
static _Alignas(16) uint8_t rx_data[NET_DATA_SIZE];
static _Alignas(16) uint8_t tx_data[NET_DATA_SIZE];

static NetInfo *const info = (NetInfo *) shared;
static net_queue_handle_t driver_rx;
static net_queue_handle_t driver_tx;

/* What the client was told, and the last frame's first byte and length. */
static uint32_t frames;
static uint8_t first_bytes[2 * NET_BUFFERS];
static uint32_t last_length;
static uint32_t links_told;
static bool link_now;
static uint32_t readies;
static uint32_t rx_notified;
static uint32_t tx_notified;

static void received(const uint8_t *frame, uint32_t length)
{
    first_bytes[frames % (2U * NET_BUFFERS)] = frame[0];
    last_length = length;
    frames++;
}

static void link_told(bool there)
{
    links_told++;
    link_now = there;
}

static void ready(void)
{
    readies++;
}

static void notify_driver(uint32_t channel)
{
    if (channel == NET_RX_CHANNEL) {
        rx_notified++;
    } else {
        tx_notified++;
    }
}

static const CardClient client = {received, link_told, ready, notify_driver};

static void begin(uint32_t card)
{
    memset(shared, 0, sizeof(shared));
    memset(rx_data, 0, sizeof(rx_data));
    memset(tx_data, 0, sizeof(tx_data));
    frames = 0;
    links_told = 0;
    link_now = false;
    readies = 0;
    rx_notified = 0;
    tx_notified = 0;
    net_queue_init(&driver_rx, (net_queue_t *) (shared + NET_SHARED_RX_FREE),
                   (net_queue_t *) (shared + NET_SHARED_RX_ACTIVE), NET_BUFFERS);
    net_queue_init(&driver_tx, (net_queue_t *) (shared + NET_SHARED_TX_FREE),
                   (net_queue_t *) (shared + NET_SHARED_TX_ACTIVE), NET_BUFFERS);
    info->card = card;
    info->link = 1;
    info->starts = 1;
}

static const NetInfo *start(void)
{
    static CardRegions regions;

    regions = (CardRegions) {(uintptr_t) shared, (uintptr_t) rx_data, RX_PHYSICAL,
                             (uintptr_t) tx_data, TX_PHYSICAL};

    return card_start(&regions, &client);
}

static void driver_empties(void)
{
    memset(shared + NET_SHARED_RX_FREE, 0, sizeof(shared) - NET_SHARED_RX_FREE);
    info->empty_done = info->empty_asked;
}

static void start_with_card(void)
{
    begin(NET_CARD_READY);
    (void) start();
    driver_empties();
    (void) card_serve();
    /* What the driver has seen by now. */
    net_cancel_signal_free(&driver_rx);
    rx_notified = 0;
    tx_notified = 0;
}

static void test_wanted_frames(void)
{
    start_with_card();
    rx_notified = 0;
    card_want(0);
    host_expect("nothing more is wanted at first", info->wanted == 0 && rx_notified == 0);
    card_want(NET_WANTS_GROUPS);
    host_expect("what is wanted is told the driver",
                info->wanted == NET_WANTS_GROUPS && rx_notified == 1U);
    card_want(NET_WANTS_GROUPS);
    host_expect_u32("once", rx_notified, 1U);
    card_want(0);
    host_expect("and what is not any more", info->wanted == 0 && rx_notified == 2U);
}

/* The driver has received a frame into the client's next buffer. */
static bool driver_receives(uint8_t value, uint32_t length)
{
    net_buff_desc_t buffer;

    if (net_dequeue_free(&driver_rx, &buffer) != 0) {
        return false;
    }
    host_expect_u32("a free buffer has nothing in it", buffer.len, 0);
    rx_data[buffer.io_or_offset - RX_PHYSICAL] = value;
    buffer.len = (uint16_t) length;

    return net_enqueue_active(&driver_rx, buffer) == 0;
}

/* The driver has sent the next frame; its first byte, or 0 when there is none. */
static uint8_t driver_sends(uint32_t *length_out)
{
    net_buff_desc_t buffer;

    if (net_dequeue_active(&driver_tx, &buffer) != 0) {
        return 0;
    }

    uint8_t value = tx_data[buffer.io_or_offset - TX_PHYSICAL];

    *length_out = buffer.len;
    buffer.len = 0;
    (void) net_enqueue_free(&driver_tx, buffer);

    return value;
}

static void test_start(void)
{
    begin(NET_CARD_NONE);
    host_expect("no card", start() == NULL);
    host_expect("nothing asked of nobody", rx_notified == 0 && info->empty_asked == 0);

    begin(NET_CARD_READY);
    host_expect("a card", start() == info);
    host_expect("its driver asked for empty rings", info->empty_asked == 1U && rx_notified == 1U);
    host_expect("no more yet", !card_serve());
    host_expect("nothing put in rings that are not empty",
                net_queue_length(driver_rx.free) == 0 && net_queue_length(driver_tx.free) == 0);
    host_expect("nor taken from them", card_place() == NULL);
    host_expect("nor said of the link", links_told == 0);

    driver_empties();
    (void) card_serve();
    host_expect("every buffer to receive in", net_queue_length(driver_rx.free) == NET_BUFFERS);
    host_expect("and to send from", net_queue_length(driver_tx.free) == NET_BUFFERS);
    host_expect_u32("which the driver is told", rx_notified, 2U);
    host_expect_u32("places for who wanted one", readies, 1U);
    host_expect("the link told", links_told == 1U && link_now);
}

static void test_receiving(void)
{
    start_with_card();
    host_expect("a link of this start's", links_told == 1U && link_now);
    net_request_signal_free(&driver_rx);
    host_expect("a frame", driver_receives(7, 60));
    /* It tells of the first alone, and then waits to be asked. */
    net_cancel_signal_active(&driver_rx);
    host_expect("and no other", !card_serve());
    host_expect("the driver is asked to tell of the next", net_require_signal_active(&driver_rx));
    host_expect("told of", frames == 1U && first_bytes[0] == 7 && last_length == 60U);
    host_expect("its buffer given back, and the driver told, which had asked",
                net_queue_length(driver_rx.free) == NET_BUFFERS && rx_notified == 1U);
    (void) card_serve();
    host_expect("nothing to tell", frames == 1U && rx_notified == 1U);

    /* As many as there are buffers: in two goes, each buffer free again. */
    frames = 0;
    for (uint32_t i = 0; i < NET_BUFFERS; i++) {
        host_expect("a buffer", driver_receives((uint8_t) (i + 1U), 100U + i));
    }
    host_expect("no other", !driver_receives(0, 60));
    host_expect("some, and more to come", card_serve() && frames == NET_BUFFERS / 2U);
    while (card_serve()) {
    }
    host_expect_u32("all", frames, NET_BUFFERS);
    for (uint32_t i = 0; i < NET_BUFFERS; i++) {
        host_expect_u32("in their order", first_bytes[i], i + 1U);
    }
    host_expect("the driver not told, which had not asked", rx_notified == 1U);
    host_expect("every buffer free", net_queue_length(driver_rx.free) == NET_BUFFERS);

    /* No frame of the client's: outside its region, in the middle of a buffer, longer than one. */
    static const net_buff_desc_t odd[] = {
        {RX_PHYSICAL + NET_DATA_SIZE, 60, 0},
        {RX_PHYSICAL - NET_BUFFER_SIZE, 60, 0},
        {RX_PHYSICAL + 2U, 60, 0},
        {RX_PHYSICAL, NET_BUFFER_SIZE + 1U, 0},
    };

    for (uint32_t i = 0; i < sizeof(odd) / sizeof(odd[0]); i++) {
        (void) net_enqueue_active(&driver_rx, odd[i]);
    }
    frames = 0;
    (void) card_serve();
    host_expect_u32("what is no frame is passed over", frames, 0);
}

static void test_sending(void)
{
    uint32_t length = 0;
    uint8_t *place;

    start_with_card();
    place = card_place();
    host_expect("a place", place >= tx_data && place < tx_data + sizeof(tx_data));
    place[0] = 9;
    card_send(60);
    host_expect_u32("the driver is told, who asked", tx_notified, 1U);
    place = card_place();
    place[0] = 10;
    card_send(1514);
    host_expect_u32("once, until it asks again", tx_notified, 1U);
    host_expect("the first", driver_sends(&length) == 9 && length == 60U);
    host_expect("and the second", driver_sends(&length) == 10 && length == 1514U);
    host_expect("the driver need not tell of what nobody waits for",
                !net_require_signal_free(&driver_tx));

    for (uint32_t i = 0; i < NET_BUFFERS; i++) {
        place = card_place();
        host_expect("a place for each buffer", place != NULL);
        place[0] = (uint8_t) (i + 1U);
        card_send(100);
    }
    host_expect("no more places", card_place() == NULL);
    host_expect("the driver is to tell of one", net_require_signal_free(&driver_tx));
    readies = 0;
    (void) card_serve();
    host_expect_u32("none yet", readies, 0);
    host_expect("one sent", driver_sends(&length) == 1);
    (void) card_serve();
    host_expect_u32("a place again", readies, 1U);
    (void) card_serve();
    host_expect_u32("told once", readies, 1U);
    host_expect("and there it is", card_place() != NULL);
}

/* The driver ends with frames everywhere, and another starts. */
static void test_driver_again(void)
{
    uint32_t length;

    start_with_card();
    (void) driver_receives(1, 60);
    for (uint32_t i = 0; i < 10U; i++) {
        card_place()[0] = 1;
        card_send(60);
    }
    info->starts++;
    rx_notified = 0;
    frames = 0;
    links_told = 0;
    (void) card_serve();
    host_expect("the new one is asked for empty rings",
                info->empty_asked == 2U && rx_notified == 1U);
    host_expect("what the old one had is left alone", frames == 0 && card_place() == NULL);
    (void) card_serve();
    host_expect("asked once", info->empty_asked == 2U && rx_notified == 1U);

    driver_empties();
    info->link = 0;
    readies = 0;
    (void) card_serve();
    host_expect("every buffer is there again", net_queue_length(driver_rx.free) == NET_BUFFERS &&
                                                   net_queue_length(driver_tx.free) == NET_BUFFERS);
    host_expect("who waited for a place is told", readies == 1U);
    host_expect("and of the link, which has gone", links_told == 1U && !link_now);
    card_place()[0] = 77;
    card_send(60);
    host_expect("frames go", driver_sends(&length) == 77);
}

void test_tcpip_card(void)
{
    test_wanted_frames();
    test_start();
    test_receiving();
    test_sending();
    test_driver_again();
}
