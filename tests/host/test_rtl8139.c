/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <setjmp.h>
#include <string.h>

#include "microkit.h"

/*
 * The RTL8139's driver (ADR-692) over a card of the test's own, for what
 * QEMU's never does: a frame the card gives up on or runs out of while it
 * sends, a header that is none, a bus error, a card pulled out, one that
 * never comes back from its reset, and an overflow that stays raised until
 * the driver makes room. The driver is its own source, its port accesses
 * and its calls answered here.
 */

static uint32_t card_in(uint32_t port, uint32_t bytes);
static void card_out(uint32_t port, uint32_t value);

#define microkit_x86_ioport_read_8(id, port) card_in((uint32_t) (port), 1)
#define microkit_x86_ioport_read_16(id, port) card_in((uint32_t) (port), 2)
#define microkit_x86_ioport_read_32(id, port) card_in((uint32_t) (port), 4)
#define microkit_x86_ioport_write_8(id, port, data) card_out((uint32_t) (port), (data))
#define microkit_x86_ioport_write_16(id, port, data) card_out((uint32_t) (port), (data))
#define microkit_x86_ioport_write_32(id, port, data) card_out((uint32_t) (port), (data))
#define init rtl8139_init
#define notified rtl8139_notified
#include "rtl8139.c"

#define PORT 0xC000U
#define LINE 11U
#define IRQ_CHANNEL 10U
/* Where the card would find the regions, nothing to do with where they are here. */
#define RX_PHYSICAL 0x00300000U
#define TX_PHYSICAL 0x00400000U
#define RING_PHYSICAL 0x00500000U
#define RING_REGION 0x9000U

#define TX_OWN 0x2000U
/* An interrupt line still up after this many interrupts would never go down. */
#define INTERRUPTS_MAX 20U
/* More reads of the events in one interrupt than any needs. */
#define LOOKS_MAX 100U

/* The card, as Realtek's guide has it. A reset there does not take its events, nor their mask. */
static struct
{
    bool gone;
    bool stuck_in_reset;
    bool link;
    /* Its configuration open to be written, and written so that the card is awake. */
    bool unlocked;
    bool awake;
    uint32_t command;
    uint32_t mask;
    uint32_t status;
    uint32_t rx_configuration;
    uint32_t group_bins[2];
    uint32_t tx_configuration;
    uint32_t read_pointer;
    uint32_t written;
    uint32_t ring;
    uint32_t tx_status[TX_DESCRIPTORS];
    uint32_t tx_address[TX_DESCRIPTORS];
    /* The descriptor whose turn it is to be written, and to be sent. */
    uint32_t tx_next;
    uint32_t tx_due;
    uint32_t out_of_turn;
    uint32_t resets;
    /* Nothing goes into the ring after an overflow, until the driver ends it as the card wants. */
    bool rx_stopped;
    /* The times its events were read in one interrupt. */
    uint32_t looks;
} fake;

static _Alignas(16) uint8_t shared[NET_SHARED_SIZE];
static _Alignas(16) uint8_t rx_data[NET_DATA_SIZE];
static _Alignas(16) uint8_t tx_data[NET_DATA_SIZE];
static _Alignas(16) uint8_t ring[RING_REGION];

/* The driver's client: its ends of the queues, and what it was told. */
static net_queue_handle_t client_rx;
static net_queue_handle_t client_tx;
/* Its buffers handed out in turn, each region's from its first. */
static uint32_t rx_next;
static uint32_t tx_next;
static uint32_t rx_told;
static uint32_t tx_told;
static uint32_t acknowledged;

/* The driver's way out when it has no card: back to the test. */
static jmp_buf way_out;
static bool left;

void forever95_leave(void)
{
    left = true;
    longjmp(way_out, 1);
}

void microkit_dbg_putc(int c)
{
    (void) c;
}

void microkit_dbg_puts(const char *s)
{
    (void) s;
}

void microkit_notify(microkit_channel ch)
{
    if (ch == NET_RX_CHANNEL) {
        rx_told++;
    } else {
        tx_told++;
    }
}

void microkit_irq_ack(microkit_channel ch)
{
    if (ch == IRQ_CHANNEL) {
        acknowledged++;
    }
}

static uint32_t ring_used(void)
{
    return (fake.written - (fake.read_pointer + 16U)) % RTL8139_RING_SIZE;
}

static uint32_t card_in(uint32_t port, uint32_t bytes)
{
    static const uint8_t address[NET_ADDRESS_SIZE] = {0x52, 0x54, 0x00, 0x95, 0x00, 0x01};
    uint32_t offset = port - PORT;

    if (fake.gone) {
        return 0xFFFFFFFFU >> (8U * (4U - bytes));
    }
    if (offset < NET_ADDRESS_SIZE) {
        return address[offset];
    }
    if (offset >= TX_STATUS && offset < TX_ADDRESS) {
        return fake.tx_status[(offset - TX_STATUS) / 4U];
    }
    switch (offset) {
    case COMMAND:
        return fake.command | (ring_used() == 0 ? COMMAND_RX_EMPTY : 0);
    case RX_WRITTEN:
        return fake.written;
    case EVENT_STATUS:
        /* A driver that would look for ever is let go, to be told of below. */
        return ++fake.looks < LOOKS_MAX ? fake.status : 0;
    case TX_CONFIGURATION:
        return fake.tx_configuration | 0x74000000U;
    case MEDIA_STATUS:
        return fake.link ? 0 : MEDIA_NO_LINK;
    default:
        return 0;
    }
}

static void card_out(uint32_t port, uint32_t value)
{
    uint32_t offset = port - PORT;

    if (offset >= TX_STATUS && offset < TX_ADDRESS) {
        uint32_t slot = (offset - TX_STATUS) / 4U;

        fake.out_of_turn += slot != fake.tx_next % TX_DESCRIPTORS ? 1U : 0;
        fake.tx_next++;
        fake.tx_status[slot] = value;
        return;
    }
    if (offset >= TX_ADDRESS && offset < RX_RING) {
        fake.tx_address[(offset - TX_ADDRESS) / 4U] = value;
        return;
    }
    switch (offset) {
    case COMMAND:
        /* As a real card is taken to begin its ring anew when it receives again (PROVISIONAL). */
        if ((value & ~fake.command & COMMAND_RX_ON) != 0) {
            fake.written = 0;
            fake.read_pointer = 0xFFF0U;
        }
        fake.command = value;
        if ((value & COMMAND_RESET) != 0) {
            fake.resets++;
            fake.command = fake.stuck_in_reset ? COMMAND_RESET : 0;
            fake.rx_configuration = 0;
            fake.tx_configuration = 0;
            fake.read_pointer = 0xFFF0U;
            fake.written = 0;
            fake.rx_stopped = false;
            fake.tx_next = 0;
            fake.tx_due = 0;
            for (uint32_t i = 0; i < TX_DESCRIPTORS; i++) {
                fake.tx_status[i] = TX_OWN;
            }
        }
        break;
    case CONFIGURATION_LOCK:
        fake.unlocked = value == CONFIGURATION_UNLOCKED;
        break;
    case CONFIGURATION_1:
        fake.awake = fake.unlocked && value == CONFIGURATION_1_AWAKE;
        break;
    case RX_RING:
        fake.ring = value;
        break;
    case RX_READ_POINTER:
        fake.read_pointer = value;
        break;
    case EVENT_MASK:
        fake.mask = value;
        break;
    case EVENT_STATUS:
        /*
         * As Realtek's programming guide has it: an overflow is not over before
         * there is room again, one of the card's own memory ends with the ring's
         * event alone, and receiving goes on once RX_OK is cleared after that.
         */
        if (ring_used() != 0) {
            value &= ~EVENTS_RX_LOST;
        } else {
            if ((value & EVENT_RX_RING_FULL) == 0) {
                value &= ~EVENT_RX_FIFO_FULL;
            }
            if ((value & EVENT_RX_OK) != 0) {
                fake.rx_stopped = false;
            }
        }
        fake.status &= ~value;
        break;
    /* It takes neither before its own direction is on. */
    case TX_CONFIGURATION:
        fake.tx_configuration = (fake.command & COMMAND_TX_ON) != 0 ? value : 0;
        break;
    case RX_CONFIGURATION:
        fake.rx_configuration = (fake.command & COMMAND_RX_ON) != 0 ? value : 0;
        /* QEMU's does so here. */
        fake.written = 0;
        fake.read_pointer = 0xFFF0U;
        break;
    case RX_GROUP_BINS:
        fake.group_bins[0] = value;
        break;
    case RX_GROUP_BINS + 4U:
        fake.group_bins[1] = value;
        break;
    default:
        break;
    }
}

static bool line_up(void)
{
    return !fake.gone && (fake.status & fake.mask) != 0;
}

/* The interrupts the driver gets while the card holds its line, each acknowledged. */
static uint32_t interrupts(void)
{
    uint32_t count = 0;

    while (line_up() && count < INTERRUPTS_MAX) {
        acknowledged = 0;
        fake.looks = 0;
        rtl8139_notified(IRQ_CHANNEL);
        host_expect_u32("each interrupt acknowledged once", acknowledged, 1U);
        host_expect("and its events read no more than they need", fake.looks < LOOKS_MAX);
        count++;
    }

    return count;
}

/* A frame of @p length bytes, all of them @p value, from the wire into the ring. */
static void card_receives(uint8_t value, uint32_t length, uint32_t header_status)
{
    uint32_t bytes = (RTL8139_RING_HEADER + length + 4U + 3U) & ~3U;

    if (fake.rx_stopped) {
        return;
    }
    if (ring_used() + bytes >= RTL8139_RING_SIZE) {
        fake.status |= EVENT_RX_RING_FULL;
        fake.rx_stopped = true;
        return;
    }

    uint32_t header = (length + 4U) << 16 | header_status;

    memcpy(ring + fake.written, &header, sizeof(header));
    memset(ring + fake.written + sizeof(header), value, length);
    fake.written = (fake.written + bytes) % RTL8139_RING_SIZE;
    fake.status |= EVENT_RX_OK;
}

/* The card is done with the frame whose turn it is. */
static void card_sends(uint32_t outcome)
{
    fake.tx_status[fake.tx_due % TX_DESCRIPTORS] |= TX_OWN | outcome;
    fake.tx_due++;
    fake.status |= (outcome & TX_OK) != 0 ? EVENT_TX_OK : EVENT_TX_ERROR;
}

static void client_gives_buffers(uint32_t count)
{
    for (uint32_t i = 0; i < count; i++) {
        net_buff_desc_t buffer = {RX_PHYSICAL + (rx_next++ % NET_BUFFERS) * NET_BUFFER_SIZE, 0, 0};

        (void) net_enqueue_free(&client_rx, buffer);
    }
    if (net_require_signal_free(&client_rx)) {
        net_cancel_signal_free(&client_rx);
        rtl8139_notified(NET_RX_CHANNEL);
    }
}

/* Hands the driver @p count frames of @p length bytes, each from the next buffer of the region. */
static void client_sends(uint32_t count, uint32_t length)
{
    for (uint32_t i = 0; i < count; i++) {
        net_buff_desc_t frame = {TX_PHYSICAL + (tx_next++ % NET_BUFFERS) * NET_BUFFER_SIZE,
                                 (uint16_t) length, 0};

        (void) net_enqueue_active(&client_tx, frame);
    }
    if (net_require_signal_active(&client_tx)) {
        net_cancel_signal_active(&client_tx);
        rtl8139_notified(NET_TX_CHANNEL);
    }
}

static uint32_t client_gets_back(void)
{
    net_buff_desc_t buffer;
    uint32_t count = 0;

    while (net_dequeue_free(&client_tx, &buffer) == 0) {
        count++;
    }
    net_request_signal_free(&client_tx);

    return count;
}

/* The driver started, or started again beside a client that goes on. */
static NetInfo *start(uint32_t port, uint32_t line)
{
    card = false;
    rings_known = false;
    tx_head = 0;
    tx_tail = 0;
    tx_threshold = TX_THRESHOLD_START;
    restarts_in_vain = 0;

    card_base = port;
    irq = IRQ_CHANNEL;
    irq_line = line;
    shared_at = (uintptr_t) shared;
    rx_data_at = (uintptr_t) rx_data;
    rx_data_paddr = RX_PHYSICAL;
    tx_data_at = (uintptr_t) tx_data;
    tx_data_paddr = TX_PHYSICAL;
    ring_at = (uintptr_t) ring;
    ring_paddr = RING_PHYSICAL;
    left = false;
    if (setjmp(way_out) == 0) {
        rtl8139_init();
    }

    return (NetInfo *) (shared + NET_SHARED_INFO);
}

/* The client, which has just started or found that the driver has, begins with empty rings. */
static void client_begins(NetInfo *found)
{
    found->empty_asked++;
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("the rings emptied", found->empty_done, found->empty_asked);
    host_expect("all four",
                net_queue_empty_free(&client_rx) && net_queue_empty_active(&client_rx) &&
                    net_queue_empty_free(&client_tx) && net_queue_empty_active(&client_tx));
    rx_next = 0;
    tx_next = 0;
}

/* A machine just started, its memory empty and its card as something before us left it. */
static void new_machine(void)
{
    memset(&fake, 0, sizeof(fake));
    fake.link = true;
    fake.mask = EVENTS_ALL;
    fake.status = EVENT_BUS_ERROR | EVENT_RX_OK;
    memset(shared, 0, sizeof(shared));
    memset(ring, 0, sizeof(ring));
    rx_next = 0;
    tx_next = 0;
    rx_told = 0;
    tx_told = 0;
    net_queue_init(&client_rx, (net_queue_t *) (shared + NET_SHARED_RX_FREE),
                   (net_queue_t *) (shared + NET_SHARED_RX_ACTIVE), NET_BUFFERS);
    net_queue_init(&client_tx, (net_queue_t *) (shared + NET_SHARED_TX_FREE),
                   (net_queue_t *) (shared + NET_SHARED_TX_ACTIVE), NET_BUFFERS);
}

static NetInfo *start_with_card(void)
{
    new_machine();

    NetInfo *found = start(PORT, LINE);

    client_begins(found);
    client_gives_buffers(NET_BUFFERS);
    rx_told = 0;

    return found;
}

/* The client's word about more frames, before the card is started, after that, and through a reset.
 */
static void check_wanted_frames(void)
{
    NetInfo *found = start_with_card();

    host_expect_u32("all bins of groups open", fake.group_bins[0] & fake.group_bins[1],
                    0xFFFFFFFFU);
    found->wanted = NET_WANTS_GROUPS;
    host_expect_u32("the card hears nothing by itself", fake.rx_configuration,
                    RX_CONFIGURATION_VALUE);
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("groups' frames on request", fake.rx_configuration,
                    RX_CONFIGURATION_VALUE | 0x4U);
    found->wanted = NET_WANTS_ALL;
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("everybody's", fake.rx_configuration, RX_CONFIGURATION_VALUE | 0x5U);
    fake.rx_configuration = 0;
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("the card is told once", fake.rx_configuration, 0);
    client_begins(found);
    host_expect_u32("and again after a reset", fake.rx_configuration,
                    RX_CONFIGURATION_VALUE | 0x5U);

    /* A frame that the ring has then is taken out first, and the next one is found. */
    net_buff_desc_t frame;
    uint32_t came = 0;

    client_gives_buffers(NET_BUFFERS);
    card_receives(0x11, 100, 1);
    found->wanted = 0;
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("until they are wanted no more", fake.rx_configuration, RX_CONFIGURATION_VALUE);
    host_expect_u32("both directions on again", fake.command, COMMAND_RX_ON | COMMAND_TX_ON);
    card_receives(0x22, 200, 1);
    (void) interrupts();
    while (net_dequeue_active(&client_rx, &frame) == 0) {
        came = came << 16 | frame.len;
    }
    host_expect_u32("no frame lost and none made up", came, 100U << 16 | 200U);
    host_expect_u32("nor the card reset for it", found->restarts, 0);
}

static void check_card_start(void)
{
    NetInfo *found = start_with_card();
    static const uint8_t address[NET_ADDRESS_SIZE] = {0x52, 0x54, 0x00, 0x95, 0x00, 0x01};

    host_expect("a card, its address and its link",
                found->card == NET_CARD_READY && found->link == 1U &&
                    memcmp(found->address, address, sizeof(address)) == 0);
    host_expect_u32("both directions on", fake.command, COMMAND_RX_ON | COMMAND_TX_ON);
    host_expect_u32("told how to receive once on", fake.rx_configuration, RX_CONFIGURATION_VALUE);
    host_expect_u32("told how to send once on", fake.tx_configuration, TX_CONFIGURATION_VALUE);
    host_expect_u32("the ring's own address", fake.ring, RING_PHYSICAL);
    host_expect_u32("every event wanted", fake.mask, EVENTS_ALL);
    host_expect("events from before are not its own", !line_up());
    host_expect("the card awake, and its configuration locked again", fake.awake && !fake.unlocked);

    /* The driver ended with four frames in the card and two waiting, and is started again. */
    client_sends(6, 100);
    fake.mask = 0;
    fake.command = 0;
    fake.tx_next = 0;
    host_expect_u32("started twice", start(PORT, LINE)->starts, 2U);
    host_expect_u32("its client is told", rx_told, 1U);
    rtl8139_notified(NET_TX_CHANNEL);
    host_expect("nothing done with rings it does not know",
                fake.tx_next == 0 && net_queue_length(client_tx.active) == 2U);
    host_expect("nor with the card", (fake.command & COMMAND_RX_ON) == 0 && fake.mask == 0);
    client_begins(found);
    client_gives_buffers(NET_BUFFERS);
    client_sends(1, 100);
    host_expect_u32("then a frame goes", fake.tx_next, 1U);
}

/* A client that starts anew while the driver goes on, with frames in the card and in every ring. */
static void check_client_again(void)
{
    NetInfo *found = start_with_card();

    client_sends(6, 100);
    card_sends(TX_OK);
    card_receives(1, 100, 1);
    (void) interrupts();
    host_expect_u32("something in every ring", net_queue_length(client_tx.free), 1U);
    rtl8139_notified(NET_RX_CHANNEL);
    host_expect_u32("a word about buffers empties nothing", net_queue_length(client_rx.active), 1U);

    client_begins(found);
    host_expect_u32("and is told", rx_told, 2U);
    host_expect("the card at work again",
                fake.command == (COMMAND_RX_ON | COMMAND_TX_ON) && fake.mask == EVENTS_ALL);
    client_gives_buffers(NET_BUFFERS);
    client_sends(5, 100);
    card_sends(TX_OK);
    (void) interrupts();
    host_expect_u32("what was in the card before is nobody's", client_gets_back(), 1U);
    card_receives(2, 100, 1);
    (void) interrupts();
    host_expect_u32("and a frame comes", net_queue_length(client_rx.active), 1U);

    fake.stuck_in_reset = true;
    client_begins(found);
    host_expect("a card that does not come back is given up",
                found->card == NET_CARD_NONE && found->link == 0);
    client_sends(3, 100);
    host_expect_u32("and its client loses no buffer", client_gets_back(), 3U);
}

static void check_card_missing(void)
{
    new_machine();
    host_expect("no card", start(0, 0)->card == NET_CARD_NONE && left);
    host_expect("a card with no interrupt line", start(PORT, 0)->card == NET_CARD_NONE && left);
    fake.stuck_in_reset = true;
    host_expect("a card that never ends its reset",
                start(PORT, LINE)->card == NET_CARD_NONE && left);
    fake.gone = true;
    host_expect("one that does not answer", start(PORT, LINE)->card == NET_CARD_NONE && left);
}

/* A frame after an overflow, the client's buffers given back first. */
static void check_card_receives_again(const char *what, const NetInfo *found)
{
    net_buff_desc_t frame = {0, 0, 0};
    uint32_t before = found->rx_frames;

    while (net_dequeue_active(&client_rx, &frame) == 0) {
        client_gives_buffers(1);
    }
    card_receives(1, 100, 1);
    host_expect_u32(what, interrupts(), 1U);
    host_expect_u32("the next frame comes", found->rx_frames, before + 1U);
}

/* Frames of every length, more of them than the ring has room for, one after the other. */
static void check_card_receiving(void)
{
    NetInfo *found = start_with_card();
    net_buff_desc_t frame = {0, 0, 0};
    uint32_t wrong = 0;

    /* Three times round the ring, each frame taken before the next comes. */
    for (uint32_t i = 0; i < 100U; i++) {
        uint32_t length = NET_FRAME_MAX - i % 7U;

        card_receives((uint8_t) i, length, 1);
        host_expect_u32("one interrupt a frame", interrupts(), 1U);
        if (net_dequeue_active(&client_rx, &frame) != 0 || frame.len != length) {
            wrong++;
            continue;
        }

        const uint8_t *bytes = rx_data + (frame.io_or_offset - RX_PHYSICAL);

        wrong += bytes[0] != (uint8_t) i || bytes[length - 1U] != (uint8_t) i ? 1U : 0;
        client_gives_buffers(1);
    }
    host_expect_u32("every frame whole, across the ring's end too", wrong, 0U);
    host_expect_u32("and counted", found->rx_frames, 100U);

    /* More at once than the ring takes: the card says so until there is room again. */
    while ((fake.status & EVENT_RX_RING_FULL) == 0) {
        card_receives(0, 1000, 1);
    }
    host_expect("an overflow is over once the ring is empty", interrupts() < INTERRUPTS_MAX);
    host_expect("and counted", found->rx_overflows != 0 && found->restarts == 0);
    check_card_receives_again("after a full ring", found);

    /* The card's own memory full, with nothing in the ring: the driver has no frame to take. */
    fake.status |= EVENT_RX_FIFO_FULL;
    fake.rx_stopped = true;
    host_expect("a full card is over too", interrupts() < INTERRUPTS_MAX);
    check_card_receives_again("after a full card", found);
}

/* The client holds every buffer: the ring fills, the overflow stays, and the line goes quiet. */
static void check_card_waiting(void)
{
    NetInfo *found = start_with_card();
    net_buff_desc_t frame = {0, 0, 0};
    uint32_t in_ring = 0;

    for (uint32_t i = 0; i < NET_BUFFERS; i++) {
        card_receives((uint8_t) i, 1000, 1);
        (void) interrupts();
    }
    host_expect("no wait yet", found->rx_waits == 0 && (fake.mask & EVENTS_RX) == EVENTS_RX);
    while ((fake.status & EVENT_RX_RING_FULL) == 0) {
        card_receives((uint8_t) (NET_BUFFERS + in_ring), 1000, 1);
        in_ring += (fake.status & EVENT_RX_RING_FULL) == 0 ? 1U : 0;
        host_expect("a line that goes down", interrupts() <= 1U);
    }
    host_expect("the ring holds frames of its own", in_ring > 20U);
    host_expect("no interrupt about receiving meanwhile", (fake.mask & EVENTS_RX) == 0);
    client_sends(1, 100);
    card_sends(TX_OK);
    host_expect_u32("sending goes on", interrupts(), 1U);
    host_expect_u32("and its frame comes back", client_gets_back(), 1U);

    uint32_t taken = 0;
    uint32_t wrong = 0;

    while (net_dequeue_active(&client_rx, &frame) == 0) {
        wrong += rx_data[frame.io_or_offset - RX_PHYSICAL] != (uint8_t) taken ? 1U : 0;
        taken++;
        client_gives_buffers(1);
        (void) interrupts();
    }
    host_expect_u32("every frame there was room for", taken, NET_BUFFERS + in_ring);
    host_expect_u32("in order", wrong, 0U);
    host_expect("receiving is told of again", (fake.mask & EVENTS_RX) == EVENTS_RX && !line_up());
    check_card_receives_again("and goes on", found);
    host_expect_u32("the card not reset", found->restarts, 0U);
}

static void check_card_sending(void)
{
    NetInfo *found = start_with_card();

    client_sends(6, 100);
    host_expect_u32("the card is given four at a time", fake.tx_next, TX_DESCRIPTORS);
    host_expect("and no more are asked for meanwhile", !net_require_signal_active(&client_tx));
    host_expect_u32("the first frame's place", fake.tx_address[0], TX_PHYSICAL);
    host_expect_u32("its length, and when to start sending it", fake.tx_status[0],
                    TX_THRESHOLD_START << TX_THRESHOLD_SHIFT | 100U);
    card_sends(TX_OK);
    host_expect_u32("the end of one is an interrupt", interrupts(), 1U);
    host_expect_u32("told of its buffer", tx_told, 1U);
    host_expect_u32("and the fifth's turn", fake.tx_next, 5U);
    for (uint32_t i = 0; i < 5U; i++) {
        card_sends(TX_OK);
        (void) interrupts();
    }
    host_expect("all sent, and all back", found->tx_frames == 6U && client_gets_back() == 6U);
    host_expect_u32("each descriptor in its turn", fake.out_of_turn, 0U);

    /* The card emptied its own memory before the DMA had the rest: it sends the frame again. */
    client_sends(1, 100);
    card_sends(TX_OWN | TX_UNDERRUN);
    (void) interrupts();
    client_sends(1, 100);
    host_expect("a frame it ran out of counts as sent, and the next starts later",
                found->tx_frames == 7U &&
                    fake.tx_status[7U % TX_DESCRIPTORS] ==
                        ((TX_THRESHOLD_START + 1U) << TX_THRESHOLD_SHIFT | 100U));
}

/* Whatever makes the driver reset its card, the frames in it come back and the next ones go. */
static void check_card_restart(const char *what, void (*break_it)(void))
{
    NetInfo *found = start_with_card();
    uint32_t resets = fake.resets;

    /* One before them, so that the frames in the card do not start at its first descriptor. */
    client_sends(1, 100);
    card_sends(TX_OK);
    (void) interrupts();
    (void) client_gets_back();
    tx_told = 0;
    client_sends(6, 100);
    break_it();
    host_expect("a line that goes down again", interrupts() < INTERRUPTS_MAX);
    host_expect(what, fake.resets == resets + 1U && found->restarts == 1U);
    host_expect("the frames it held are lost, their buffers not",
                tx_told == 1U && client_gets_back() == 4U);
    host_expect_u32("and counted", found->tx_errors, 4U);
    host_expect_u32("the two behind them are in the card", fake.tx_next, 2U);
    card_sends(TX_OK);
    card_sends(TX_OK);
    (void) interrupts();
    host_expect("and go", client_gets_back() == 2U && fake.out_of_turn == 0);

    card_receives(0x5A, 200, 1);
    (void) interrupts();

    net_buff_desc_t frame = {0, 0, 0};

    host_expect("a frame comes, from the ring's start",
                net_dequeue_active(&client_rx, &frame) == 0 && frame.len == 200U &&
                    rx_data[frame.io_or_offset - RX_PHYSICAL] == 0x5A);
}

static void give_up_a_frame(void)
{
    card_sends(TX_ABORTED);
}

static void write_no_header(void)
{
    card_receives(0, 100, 0);
}

static void fail_on_the_bus(void)
{
    fake.status |= EVENT_BUS_ERROR;
}

/* As many resets as the driver bears with no frame in between. */
static void reset_all_but_once(void)
{
    for (uint32_t i = 1; i < RESTARTS_IN_VAIN; i++) {
        fail_on_the_bus();
        (void) interrupts();
    }
}

/* A card pulled out, or one that no reset helps: its client is told, and loses no buffer. */
static void check_card_lost(void)
{
    NetInfo *found = start_with_card();

    client_sends(6, 100);
    rx_told = 0;
    fake.gone = true;
    rtl8139_notified(IRQ_CHANNEL);
    host_expect("a card that no longer answers is given up",
                found->card == NET_CARD_NONE && found->link == 0 && rx_told == 1U);
    host_expect_u32("every buffer comes back", client_gets_back(), 6U);
    client_sends(2, 100);
    host_expect_u32("of later frames too", client_gets_back(), 2U);

    found = start_with_card();
    reset_all_but_once();
    host_expect_u32("seven resets in a row", found->card, NET_CARD_READY);
    card_receives(1, 100, 1);
    (void) interrupts();
    reset_all_but_once();
    host_expect_u32("a frame come in between, and seven more", found->card, NET_CARD_READY);
    client_sends(1, 100);
    card_sends(TX_OK);
    (void) interrupts();
    reset_all_but_once();
    host_expect_u32("a frame gone in between, and seven more", found->card, NET_CARD_READY);

    /* Given up with every buffer held by the client, the driver waiting for one. */
    for (uint32_t i = 0; i < NET_BUFFERS; i++) {
        card_receives(0, 100, 1);
        (void) interrupts();
    }
    reset_all_but_once();
    card_receives(0, 100, 1);
    (void) interrupts();
    host_expect("the driver waits for a buffer", (fake.mask & EVENTS_RX) == 0);
    fail_on_the_bus();
    (void) interrupts();
    host_expect_u32("the eighth is one too many", found->card, NET_CARD_NONE);
    client_gives_buffers(1);
    fake.status |= EVENT_LINK;
    host_expect("a card given up leaves its line alone", !line_up());

    /* Given up over a frame it did not send, one it received told of by the same interrupt. */
    found = start_with_card();
    reset_all_but_once();
    client_sends(1, 100);
    card_sends(TX_ABORTED);
    card_receives(0, 100, 1);
    (void) interrupts();
    fake.status |= EVENT_LINK;
    host_expect("and whatever else its last interrupt told of",
                found->card == NET_CARD_NONE && !line_up());
}

static void check_card_link(void)
{
    NetInfo *found = start_with_card();

    rx_told = 0;
    fake.link = false;
    fake.status |= EVENT_LINK;
    (void) interrupts();
    host_expect("a cable pulled out is told of", found->link == 0 && rx_told == 1U);
    client_sends(2, 100);
    host_expect("frames come back unsent", client_gets_back() == 2U && found->tx_dropped == 2U);
    fake.link = true;
    fake.status |= EVENT_LINK;
    (void) interrupts();
    host_expect("and put back", found->link == 1U && rx_told == 2U);

    /* A reset clears the event of a change that came with it. */
    fake.link = false;
    fail_on_the_bus();
    (void) interrupts();
    host_expect("a change during a reset", found->link == 0 && rx_told == 3U);
}

void test_rtl8139(void)
{
    check_client_again();
    check_card_start();
    check_wanted_frames();
    check_card_missing();
    check_card_receiving();
    check_card_waiting();
    check_card_sending();
    check_card_restart("a frame given up is a reset", give_up_a_frame);
    check_card_restart("a header that is none is a reset", write_no_header);
    check_card_restart("a bus error is a reset", fail_on_the_bus);
    check_card_lost();
    check_card_link();
}
