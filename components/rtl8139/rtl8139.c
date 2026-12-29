/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The driver of Realtek's RTL8139 (ADR-692), serving one client through sDDF's
 * network class (ADR-691), in the parts that sDDF's own Ethernet drivers have:
 * tx_provide, tx_return, rx_return.
 *
 * The card writes every frame it receives into one ring in the driver's own
 * DMA memory, and the driver copies each into a buffer of the client's. With
 * no buffer free, frames wait in the ring, and the card drops what finds it
 * full. It sends straight from the client's buffers, up to four at a time;
 * the driver fills short frames with zeros first, which the card does not.
 */

#include <string.h>
#include <stdbool.h>
#include <stdint.h>

#include "forever95/leave.h"
#include "forever95/net_info.h"
#include "microkit.h"
#include "rx_ring.h"
#include "sddf/network/queue.h"

/* The card's registers, from its first port. */
#define CARD_ADDRESS 0x00U
#define TX_STATUS 0x10U
#define TX_ADDRESS 0x20U
#define RX_RING 0x30U
#define COMMAND 0x37U
#define RX_READ_POINTER 0x38U
#define RX_WRITTEN 0x3AU
#define EVENT_MASK 0x3CU
#define EVENT_STATUS 0x3EU
#define TX_CONFIGURATION 0x40U
#define RX_CONFIGURATION 0x44U
#define RX_GROUP_BINS 0x08U
#define CONFIGURATION_LOCK 0x50U
#define CONFIGURATION_1 0x52U
#define MEDIA_STATUS 0x58U

#define COMMAND_RX_EMPTY 0x01U
#define COMMAND_TX_ON 0x04U
#define COMMAND_RX_ON 0x08U
#define COMMAND_RESET 0x10U
#define RESET_TRIES 100000U

#define CONFIGURATION_UNLOCKED 0xC0U
#define CONFIGURATION_LOCKED 0x00U
/* No power-down: the first cards have it here, the later ones nothing that matters. */
#define CONFIGURATION_1_AWAKE 0x00U

#define MEDIA_NO_LINK 0x04U

#define EVENT_RX_OK 0x0001U
#define EVENT_RX_ERROR 0x0002U
#define EVENT_TX_OK 0x0004U
#define EVENT_TX_ERROR 0x0008U
#define EVENT_RX_RING_FULL 0x0010U
/* A changed link, or an underrun of the card's own. */
#define EVENT_LINK 0x0020U
#define EVENT_RX_FIFO_FULL 0x0040U
#define EVENT_BUS_ERROR 0x8000U
#define EVENTS_RX_LOST (EVENT_RX_RING_FULL | EVENT_RX_FIFO_FULL)
#define EVENTS_RX_OVER (EVENT_RX_OK | EVENTS_RX_LOST)
#define EVENTS_RX (EVENTS_RX_OVER | EVENT_RX_ERROR)
#define EVENTS_TX (EVENT_TX_OK | EVENT_TX_ERROR)
#define EVENTS_ALL (EVENTS_RX | EVENTS_TX | EVENT_LINK | EVENT_BUS_ERROR)
/* Every bit, which clears them all. */
#define EVENTS_EVERY 0xFFFFU

/* The standard gap between frames, and DMA in bursts of up to 2 KB. */
#define TX_CONFIGURATION_VALUE 0x03000700U
/* Which of its makers' versions the card is, in the same register. */
#define TX_CONFIGURATION_VERSION 0x7CC00000U
/*
 * The ring's size, a frame going on past its end, DMA in bursts of any size,
 * nothing given to the ring before the whole frame is in the card; frames to
 * the card's own address and broadcasts, and on request to groups, and all.
 */
#define RX_CONFIGURATION_VALUE 0x0000F78AU
#define RX_ALL 0x00000001U
#define RX_GROUPS 0x00000004U

#define TX_DESCRIPTORS 4U
#define TX_UNDERRUN 0x00004000U
#define TX_OK 0x00008000U
#define TX_ABORTED 0x40000000U
/* How much of a frame the card holds before it starts to send it, in 32-byte units. */
#define TX_THRESHOLD_SHIFT 16U
#define TX_THRESHOLD_START 8U
#define TX_THRESHOLD_MAX 63U

/* The card reads a frame from a multiple of four bytes. */
#define TX_ALIGNMENT 4U

/* A card reset this often with no frame come or gone in between is given up. */
#define RESTARTS_IN_VAIN 8U

/* Written by the start list, and the port and the line by the kernel. */
uintptr_t card_id;
uintptr_t card_base;
uintptr_t irq;
uintptr_t irq_line;
uintptr_t shared_at;
uintptr_t rx_data_at;
uintptr_t rx_data_paddr;
uintptr_t tx_data_at;
uintptr_t tx_data_paddr;
uintptr_t ring_at;
uintptr_t ring_paddr;

static NetInfo *info;
static net_queue_handle_t rx_queue;
static net_queue_handle_t tx_queue;
static bool card;
/* The client has had the rings emptied since the driver started: until then nothing in them counts.
 */
static bool rings_known;

/* The next header's place in the ring. */
static uint32_t rx_offset;
/* The client holds every buffer: frames wait in the ring, and the card tells of none. */
static bool rx_waiting;
/* What the card was told last of the client's word about that. */
static uint32_t rx_wanted;

/* The buffers handed to the card, by descriptor, and how many ever were and have come back. */
static net_buff_desc_t tx_sending[TX_DESCRIPTORS];
static uint32_t tx_tail;
static uint32_t tx_head;
static uint32_t tx_threshold = TX_THRESHOLD_START;

/* The resets since a frame last came or went. */
static uint32_t restarts_in_vain;

static uint32_t card_read_8(uint32_t offset)
{
    return (uint32_t) microkit_x86_ioport_read_8((microkit_ioport) card_id, card_base + offset);
}

static uint32_t card_read_16(uint32_t offset)
{
    return (uint32_t) microkit_x86_ioport_read_16((microkit_ioport) card_id, card_base + offset);
}

static uint32_t card_read_32(uint32_t offset)
{
    return (uint32_t) microkit_x86_ioport_read_32((microkit_ioport) card_id, card_base + offset);
}

static void card_write_8(uint32_t offset, uint32_t value)
{
    microkit_x86_ioport_write_8((microkit_ioport) card_id, card_base + offset, value);
}

static void card_write_16(uint32_t offset, uint32_t value)
{
    microkit_x86_ioport_write_16((microkit_ioport) card_id, card_base + offset, value);
}

static void card_write_32(uint32_t offset, uint32_t value)
{
    microkit_x86_ioport_write_32((microkit_ioport) card_id, card_base + offset, value);
}

static void say_number(uint32_t value, uint32_t base, uint32_t digits_min)
{
    char digits[10];
    uint32_t count = 0;

    do {
        digits[count++] = "0123456789ABCDEF"[value % base];
        value /= base;
    } while (value != 0 || count < digits_min);
    while (count != 0) {
        microkit_dbg_putc(digits[--count]);
    }
}

/* Where a buffer the client named is mapped here, or NULL when it is not all in its region. */
static uint8_t *buffer_at(const net_buff_desc_t *buffer, uintptr_t region_at,
                          uintptr_t region_paddr, uint32_t bytes)
{
    uint64_t offset = buffer->io_or_offset - region_paddr;

    if (buffer->io_or_offset < region_paddr || offset > NET_DATA_SIZE ||
        bytes > NET_DATA_SIZE - offset) {
        return NULL;
    }

    return (uint8_t *) (region_at + (uintptr_t) offset);
}

static void tell_client(uint32_t channel)
{
    microkit_notify((microkit_channel) channel);
}

/* The events the card interrupts for: none about receiving while no buffer is free. */
static uint32_t events_wanted(void)
{
    return rx_waiting ? EVENTS_ALL & ~EVENTS_RX : EVENTS_ALL;
}

static bool card_reset(void)
{
    card_write_8(COMMAND, COMMAND_RESET);
    for (uint32_t i = 0; i < RESET_TRIES; i++) {
        if ((card_read_8(COMMAND) & COMMAND_RESET) == 0) {
            return true;
        }
    }

    return false;
}

static uint32_t rx_configuration(void)
{
    uint32_t value = RX_CONFIGURATION_VALUE;

    rx_wanted = *(volatile uint32_t *) &info->wanted;
    if ((rx_wanted & (NET_WANTS_GROUPS | NET_WANTS_ALL)) != 0) {
        value |= RX_GROUPS;
    }

    return (rx_wanted & NET_WANTS_ALL) != 0 ? value | RX_ALL : value;
}

/* Everything a reset takes from the card. It wants both directions on before it is told how. */
static void card_start(void)
{
    rx_offset = 0;
    rx_waiting = false;
    card_write_32(RX_RING, (uint32_t) ring_paddr);
    card_write_8(COMMAND, COMMAND_RX_ON | COMMAND_TX_ON);
    card_write_32(TX_CONFIGURATION, TX_CONFIGURATION_VALUE);
    card_write_32(RX_CONFIGURATION, rx_configuration());
    /* The card sorts groups into 64 bins, of which a client that wants any has all. */
    card_write_32(RX_GROUP_BINS, 0xFFFFFFFFU);
    card_write_32(RX_GROUP_BINS + 4U, 0xFFFFFFFFU);
    card_write_16(RX_READ_POINTER, rtl8139_ring_read_pointer(rx_offset));
    card_write_16(EVENT_STATUS, EVENTS_EVERY);
    card_write_16(EVENT_MASK, events_wanted());
}

/* A sent buffer, or one that will not be, given back empty. */
static void give_back(const net_buff_desc_t *buffer)
{
    net_buff_desc_t empty = {buffer->io_or_offset, 0, 0};

    (void) net_enqueue_free(&tx_queue, empty);
}

static void tell_of_free_buffers(void)
{
    if (net_require_signal_free(&tx_queue)) {
        net_cancel_signal_free(&tx_queue);
        tell_client(NET_TX_CHANNEL);
    }
}

/* One frame handed to the card; false when it cannot send it, or there is no link. */
static bool tx_start(const net_buff_desc_t *buffer)
{
    uint32_t length = buffer->len;
    uint8_t *bytes = buffer_at(buffer, tx_data_at, tx_data_paddr,
                               length < NET_FRAME_MIN ? NET_FRAME_MIN : length);

    if (info->link == 0 || bytes == NULL ||
        ((uint32_t) buffer->io_or_offset & (TX_ALIGNMENT - 1U)) != 0 || length < NET_FRAME_HEADER ||
        length > NET_FRAME_MAX) {
        return false;
    }
    while (length < NET_FRAME_MIN) {
        bytes[length++] = 0;
    }
    THREAD_MEMORY_RELEASE();

    uint32_t slot = tx_tail % TX_DESCRIPTORS;

    tx_sending[slot] = *buffer;
    tx_tail++;
    card_write_32(TX_ADDRESS + 4U * slot, (uint32_t) buffer->io_or_offset);
    card_write_32(TX_STATUS + 4U * slot, (tx_threshold << TX_THRESHOLD_SHIFT) | length);

    return true;
}

/*
 * The client's frames, handed to the card while it has a descriptor for
 * them. The client is asked to tell of new ones before the queue is looked
 * at, so that none can come unsaid behind the last look.
 */
static void tx_provide(void)
{
    net_buff_desc_t buffer;
    bool dropped = false;

    net_request_signal_active(&tx_queue);
    while (tx_tail - tx_head < TX_DESCRIPTORS && net_dequeue_active(&tx_queue, &buffer) == 0) {
        if (!tx_start(&buffer)) {
            info->tx_dropped++;
            give_back(&buffer);
            dropped = true;
        }
    }
    /* With all four taken, the end of one brings the driver back here by itself. */
    if (tx_tail - tx_head == TX_DESCRIPTORS) {
        net_cancel_signal_active(&tx_queue);
    }

    if (dropped) {
        tell_of_free_buffers();
    }
}

static uint32_t link_now(void)
{
    return (card_read_8(MEDIA_STATUS) & MEDIA_NO_LINK) == 0 ? 1U : 0;
}

static void empty_ring(net_queue_t *ring)
{
    ring->head = 0;
    ring->tail = 0;
    ring->consumer_signalled = 0;
}

/*
 * The rings as they were before anybody used them, for a client that knows
 * nothing of the buffers in them or that the card has: the card forgets its
 * frames with a reset.
 */
static void empty_rings(void)
{
    if (card && !card_reset()) {
        card = false;
        info->card = NET_CARD_NONE;
        info->link = 0;
    }
    tx_head = 0;
    tx_tail = 0;
    empty_ring(rx_queue.free);
    empty_ring(rx_queue.active);
    empty_ring(tx_queue.free);
    empty_ring(tx_queue.active);
    rings_known = true;
    if (card) {
        card_start();
    }
    THREAD_MEMORY_RELEASE();
    info->empty_done = info->empty_asked;
    tell_client(NET_RX_CHANNEL);
}

static void look_at_link(void)
{
    uint32_t link = link_now();

    if (link == info->link) {
        return;
    }
    info->link = link;
    microkit_dbg_puts(link != 0 ? "link up\n" : "link down\n");
    tell_client(NET_RX_CHANNEL);
}

/*
 * The card reset and started again: what a driver of it can do about a bus
 * error, a frame it gave up sending, or a header that is none. The frames it
 * held are lost, as Ethernet allows; no buffer is.
 */
static void restart(const char *why)
{
    microkit_dbg_puts("card reset: ");
    microkit_dbg_puts(why);
    microkit_dbg_puts("\n");
    info->restarts++;

    restarts_in_vain++;
    card = card_reset() && restarts_in_vain < RESTARTS_IN_VAIN;
    if (tx_head != tx_tail) {
        for (; tx_head != tx_tail; tx_head++) {
            info->tx_errors++;
            give_back(&tx_sending[tx_head % TX_DESCRIPTORS]);
        }
        tell_of_free_buffers();
    }
    tx_head = 0;
    tx_tail = 0;
    if (card) {
        card_start();
        /* A change it would have told of went with the reset's other events. */
        look_at_link();
    } else {
        microkit_dbg_puts("the card is given up\n");
        /* One that still answers would hold its line, and nobody listens to it any more. */
        card_write_16(EVENT_MASK, 0);
        rx_waiting = false;
        info->card = NET_CARD_NONE;
        info->link = 0;
        tell_client(NET_RX_CHANNEL);
    }
    /* What waited behind the frames lost: sent, or with no card given back. */
    tx_provide();
}

/* Whether there is a free buffer; the client was asked, before the look, to say when there is. */
static bool rx_buffer_free(void)
{
    net_request_signal_free(&rx_queue);
    if (net_queue_empty_free(&rx_queue)) {
        return false;
    }
    net_cancel_signal_free(&rx_queue);

    return true;
}

/* The frames in the ring, each copied into a buffer of the client's. */
static void rx_return(void)
{
    bool enqueued = false;
    bool broken = false;

    rx_waiting = false;
    while ((card_read_8(COMMAND) & COMMAND_RX_EMPTY) == 0) {
        if (!rx_buffer_free()) {
            rx_waiting = true;
            info->rx_waits++;
            break;
        }

        /* In this order: a header is whole once the card says that it has gone past it. */
        uint32_t unread = rtl8139_ring_unread(rx_offset, card_read_16(RX_WRITTEN));
        const uint8_t *at = (const uint8_t *) (ring_at + rx_offset);
        uint32_t length = 0;
        rtl8139_ring_t found = rtl8139_ring_frame(*(const volatile uint32_t *) at, unread, &length);

        if (found == Rtl8139RingUnfinished) {
            break;
        }
        if (found == Rtl8139RingBroken) {
            broken = true;
            break;
        }

        net_buff_desc_t buffer;

        (void) net_dequeue_free(&rx_queue, &buffer);

        uint8_t *to = buffer_at(&buffer, rx_data_at, rx_data_paddr, NET_BUFFER_SIZE);

        /* No buffer of the client's: it named one that never was, and loses it. */
        if (to == NULL) {
            continue;
        }
        memcpy(to, at + RTL8139_RING_HEADER, length);
        buffer.len = (uint16_t) length;
        (void) net_enqueue_active(&rx_queue, buffer);
        enqueued = true;
        info->rx_frames++;
        restarts_in_vain = 0;
        rx_offset = rtl8139_ring_after(rx_offset, length);
        card_write_16(RX_READ_POINTER, rtl8139_ring_read_pointer(rx_offset));
    }
    card_write_16(EVENT_MASK, events_wanted());

    if (enqueued && net_require_signal_active(&rx_queue)) {
        net_cancel_signal_active(&rx_queue);
        tell_client(NET_RX_CHANNEL);
    }
    if (broken) {
        restart("a header that is none");
    }
}

/*
 * Other frames are wanted. The card is told with its receiver off, and both
 * sides begin the ring anew: QEMU's does so whenever it is told which frames to
 * take, and a real card is taken to when it receives again (PROVISIONAL: no run
 * on one). What the ring has is taken out first; what comes in between is lost,
 * as Ethernet allows.
 */
static void rx_begin_anew(void)
{
    rx_return();
    if (!card) {
        return;
    }
    rx_offset = 0;
    rx_waiting = false;
    card_write_8(COMMAND, COMMAND_TX_ON);
    card_write_32(RX_RING, (uint32_t) ring_paddr);
    card_write_8(COMMAND, COMMAND_RX_ON | COMMAND_TX_ON);
    card_write_32(RX_CONFIGURATION, rx_configuration());
    card_write_16(RX_READ_POINTER, rtl8139_ring_read_pointer(rx_offset));
    card_write_16(EVENT_MASK, events_wanted());
}

/* The frames the card has done with, oldest first. */
static void tx_return(void)
{
    bool enqueued = false;
    bool aborted = false;

    while (tx_head != tx_tail) {
        uint32_t slot = tx_head % TX_DESCRIPTORS;
        uint32_t status = card_read_32(TX_STATUS + 4U * slot);

        if ((status & (TX_OK | TX_UNDERRUN | TX_ABORTED)) == 0) {
            break;
        }
        /* The card stands on a frame it gave up on until it is reset, those behind it waiting. */
        if ((status & TX_ABORTED) != 0) {
            aborted = true;
            break;
        }
        /* A frame that ran ahead of the DMA goes out all the same; the next ones start later. */
        if ((status & TX_UNDERRUN) != 0 && tx_threshold < TX_THRESHOLD_MAX) {
            tx_threshold++;
        }
        info->tx_frames++;
        restarts_in_vain = 0;
        give_back(&tx_sending[slot]);
        enqueued = true;
        tx_head++;
    }

    if (enqueued) {
        tell_of_free_buffers();
    }
    if (aborted) {
        restart("a frame it gave up sending");
    }
}

static void handle_irq(void)
{
    while (card) {
        /* Every one at once from a card that is no longer there. */
        uint32_t events = card_read_16(EVENT_STATUS) & events_wanted();

        if (events == 0) {
            return;
        }
        /*
         * Taken before the work, so that what comes meanwhile raises the
         * interrupt again. Those about receiving are cleared together
         * (Realtek's programming guide): a full card's is over only with the
         * ring's, which stays until there is room, and the card then receives
         * again once RX_OK is cleared.
         */
        card_write_16(EVENT_STATUS, (events & EVENTS_RX) != 0 ? events | EVENTS_RX_OVER : events);
        if ((events & EVENT_BUS_ERROR) != 0) {
            restart("a bus error");
            continue;
        }
        if ((events & EVENT_LINK) != 0) {
            look_at_link();
        }
        if ((events & EVENTS_TX) != 0) {
            tx_return();
            tx_provide();
        }
        if ((events & EVENTS_RX_LOST) != 0) {
            info->rx_overflows++;
        }
        /* The card may have been given up just above, over a frame it did not send. */
        if (card && (events & EVENTS_RX) != 0) {
            rx_return();
        }
    }
}

static void say_card(void)
{
    microkit_dbg_puts("RTL8139 at ");
    say_number((uint32_t) card_base, 16, 1);
    microkit_dbg_puts("h, line ");
    say_number((uint32_t) irq_line, 10, 1);
    microkit_dbg_puts(", address ");
    for (uint32_t i = 0; i < NET_ADDRESS_SIZE; i++) {
        if (i != 0) {
            microkit_dbg_putc(':');
        }
        say_number(info->address[i], 16, 2);
    }
    microkit_dbg_puts(", version ");
    say_number(card_read_32(TX_CONFIGURATION) & TX_CONFIGURATION_VERSION, 16, 8);
    microkit_dbg_puts(info->link != 0 ? "h, link up\n" : "h, link down\n");
}

void init(void)
{
    info = (NetInfo *) (shared_at + NET_SHARED_INFO);
    info->starts++;
    net_queue_init(&rx_queue, (net_queue_t *) (shared_at + NET_SHARED_RX_FREE),
                   (net_queue_t *) (shared_at + NET_SHARED_RX_ACTIVE), NET_BUFFERS);
    net_queue_init(&tx_queue, (net_queue_t *) (shared_at + NET_SHARED_TX_FREE),
                   (net_queue_t *) (shared_at + NET_SHARED_TX_ACTIVE), NET_BUFFERS);
    info->card = NET_CARD_NONE;

    if (card_base == 0) {
        microkit_dbg_puts("no RTL8139\n");
        forever95_leave();
    }
    if (irq_line == 0) {
        microkit_dbg_puts("the RTL8139 has no interrupt line it can use\n");
        forever95_leave();
    }

    card_write_8(CONFIGURATION_LOCK, CONFIGURATION_UNLOCKED);
    card_write_8(CONFIGURATION_1, CONFIGURATION_1_AWAKE);
    card_write_8(CONFIGURATION_LOCK, CONFIGURATION_LOCKED);
    card = card_reset();
    if (!card) {
        microkit_dbg_puts("the RTL8139 does not come out of its reset\n");
        forever95_leave();
    }
    for (uint32_t i = 0; i < NET_ADDRESS_SIZE; i++) {
        info->address[i] = (uint8_t) card_read_8(CARD_ADDRESS + i);
    }
    info->link = link_now();
    say_card();
    info->card = NET_CARD_READY;
    /* A client that was there before this driver asks for the rings to be emptied. */
    tell_client(NET_RX_CHANNEL);
}

void notified(microkit_channel ch)
{
    if (ch == irq) {
        handle_irq();
        microkit_irq_ack(ch);
    } else if (ch == NET_RX_CHANNEL && info->empty_asked != info->empty_done) {
        empty_rings();
    } else if (ch == NET_RX_CHANNEL && rings_known) {
        if (rx_waiting) {
            rx_return();
        }
        if (card && *(volatile uint32_t *) &info->wanted != rx_wanted) {
            rx_begin_anew();
        }
    } else if (ch == NET_TX_CHANNEL && rings_known) {
        tx_provide();
    }
}
