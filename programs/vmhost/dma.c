/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The PC's 8237As as a DOS program sees them, after Intel's data sheet and
 * the AT's wiring: the first controller's ports at 00h, a byte apart, the
 * second's at C0h, two apart, and a page register a channel, whose places
 * follow no rule. The second controller counts words: its address is a
 * word's, and its page's lowest bit is not looked at.
 */
#include "dma.h"

#include <stddef.h>

#define FIRST_PORTS 0x00U
#define FIRST_PORTS_END 0x10U
#define SECOND_PORTS 0xC0U
#define SECOND_PORTS_END 0xE0U
#define PAGE_PORTS 0x80U
#define PAGE_PORTS_END (PAGE_PORTS + DMA_PAGES)
/* The POST's port, in the page registers' row and not theirs to answer. */
#define POST_PORT 0x80U

#define CHANNELS_EACH 4U

/* A controller's registers past its channels' addresses and counts. */
#define REGISTER_STATUS 0x8U
#define REGISTER_REQUEST 0x9U
#define REGISTER_MASK 0xAU
#define REGISTER_MODE 0xBU
#define REGISTER_CLEAR_ORDER 0xCU
#define REGISTER_CLEAR_ALL 0xDU
#define REGISTER_CLEAR_MASKS 0xEU
#define REGISTER_ALL_MASKS 0xFU

#define CHANNEL_BITS 0x03U
#define MASK_SET 0x04U
#define MODE_WAY_SHIFT 2U
#define MODE_WAY_BITS 0x03U
#define MODE_AGAIN 0x10U
#define MODE_DOWN 0x20U

#define CASCADE_CHANNEL 4U
#define NO_CHANNEL DMA_CHANNELS

/* The addresses of a page: 64 KB of bytes, or as many words. */
#define PAGE_TRANSFERS 0x10000U

/* The channel whose page is at 80h and up, NO_CHANNEL for a register that only keeps its byte. */
static const uint8_t page_channels[DMA_PAGES] = {
    NO_CHANNEL, 2, 3, 1, NO_CHANNEL, NO_CHANNEL, NO_CHANNEL, 0,
    NO_CHANNEL, 6, 7, 5, NO_CHANNEL, NO_CHANNEL, NO_CHANNEL, 4,
};

static uint8_t *page_register(Dma *dma, uint16_t port)
{
    uint32_t at = port - PAGE_PORTS;
    uint32_t channel = page_channels[at];

    return channel == NO_CHANNEL ? &dma->spare[at] : &dma->channels[channel].page;
}

/* The controller a port belongs to and the register it is there, or false. */
static bool find_register(uint16_t port, uint32_t *controller_out, uint32_t *register_out)
{
    if (port < FIRST_PORTS_END) {
        *controller_out = 0;
        *register_out = port - FIRST_PORTS;
        return true;
    }
    if (port >= SECOND_PORTS && port < SECOND_PORTS_END && (port & 1U) == 0) {
        *controller_out = 1;
        *register_out = (port - SECOND_PORTS) / 2U;
        return true;
    }

    return false;
}

static bool page_port(uint16_t port)
{
    return port > POST_PORT && port < PAGE_PORTS_END;
}

bool dma_has_port(uint16_t port)
{
    uint32_t controller;
    uint32_t number;

    return page_port(port) || find_register(port, &controller, &number);
}

static DmaChannel *channel_of(Dma *dma, uint32_t controller, uint32_t number)
{
    return &dma->channels[controller * CHANNELS_EACH + number % CHANNELS_EACH];
}

static void clear_controller(Dma *dma, uint32_t controller)
{
    dma->high_next[controller] = false;
    for (uint32_t i = 0; i < CHANNELS_EACH; i++) {
        DmaChannel *channel = channel_of(dma, controller, i);

        channel->masked = true;
        channel->ended = false;
    }
}

void dma_start(Dma *dma)
{
    for (uint32_t i = 0; i < DMA_CHANNELS; i++) {
        DmaChannel *channel = &dma->channels[i];

        channel->base_address = 0;
        channel->base_count = 0;
        channel->address = 0;
        channel->count = 0;
        channel->page = 0;
        channel->mode = 0;
    }
    for (uint32_t i = 0; i < DMA_PAGES; i++) {
        dma->spare[i] = 0;
    }
    for (uint32_t i = 0; i < DMA_CONTROLLERS; i++) {
        clear_controller(dma, i);
        dma->read_from[i] = 0;
        dma->read[i] = 0;
    }
    dma->channels[CASCADE_CHANNEL].masked = false;
}

/* Which channels have ended since the last read, a bit each, and no longer have. */
static uint8_t take_status(Dma *dma, uint32_t controller)
{
    uint8_t status = 0;

    for (uint32_t i = 0; i < CHANNELS_EACH; i++) {
        DmaChannel *channel = channel_of(dma, controller, i);

        if (channel->ended) {
            status |= (uint8_t) (1U << i);
            channel->ended = false;
        }
    }

    return status;
}

/*
 * A word's bytes, low and high in turn. The word is taken whole at its low
 * byte: a channel moves on between the two, and a program that read a low
 * byte before a carry and a high one after it would be a page off. A PC's
 * may do that, and programs read twice for it.
 */
static uint8_t read_word(Dma *dma, uint32_t controller, uint32_t number)
{
    const DmaChannel *channel = channel_of(dma, controller, number / 2U);
    bool high = dma->high_next[controller];

    dma->high_next[controller] = !high;
    if (!high || dma->read_from[controller] != number) {
        dma->read[controller] = (number & 1U) != 0 ? channel->count : channel->address;
        dma->read_from[controller] = (uint8_t) number;
    }

    return (uint8_t) (high ? dma->read[controller] >> 8 : dma->read[controller] & 0xFFU);
}

bool dma_port_in(Dma *dma, uint16_t port, uint8_t *value_out)
{
    uint32_t controller;
    uint32_t number;

    if (page_port(port)) {
        *value_out = *page_register(dma, port);
        return true;
    }
    if (!find_register(port, &controller, &number)) {
        return false;
    }
    if (number < REGISTER_STATUS) {
        *value_out = read_word(dma, controller, number);
    } else if (number == REGISTER_STATUS) {
        *value_out = take_status(dma, controller);
    } else {
        /* The others are written only; the temporary register is memory to memory's. */
        *value_out = number == REGISTER_CLEAR_ALL ? 0 : 0xFFU;
    }

    return true;
}

static void write_word(Dma *dma, uint32_t controller, uint32_t number, uint8_t value)
{
    DmaChannel *channel = channel_of(dma, controller, number / 2U);
    uint16_t *base = (number & 1U) != 0 ? &channel->base_count : &channel->base_address;

    if (dma->high_next[controller]) {
        *base = (uint16_t) ((*base & 0x00FFU) | ((uint32_t) value << 8));
    } else {
        *base = (uint16_t) ((*base & 0xFF00U) | value);
    }
    dma->high_next[controller] = !dma->high_next[controller];
    /* The one in use is written with it, a byte at a time. */
    if ((number & 1U) != 0) {
        channel->count = *base;
    } else {
        channel->address = *base;
    }
}

static void write_control(Dma *dma, uint32_t controller, uint32_t number, uint8_t value)
{
    DmaChannel *channel = channel_of(dma, controller, value & CHANNEL_BITS);

    switch (number) {
    case REGISTER_MASK:
        channel->masked = (value & MASK_SET) != 0;
        break;
    case REGISTER_MODE:
        channel->mode = value;
        break;
    case REGISTER_CLEAR_ORDER:
        dma->high_next[controller] = false;
        break;
    case REGISTER_CLEAR_ALL:
        clear_controller(dma, controller);
        break;
    case REGISTER_CLEAR_MASKS:
    case REGISTER_ALL_MASKS:
        for (uint32_t i = 0; i < CHANNELS_EACH; i++) {
            channel_of(dma, controller, i)->masked =
                number == REGISTER_ALL_MASKS && (value & (1U << i)) != 0;
        }
        break;
    /* The command register's choices, and requests by software, move nothing here. */
    default:
        break;
    }
}

bool dma_port_out(Dma *dma, uint16_t port, uint8_t value)
{
    uint32_t controller;
    uint32_t number;

    if (page_port(port)) {
        *page_register(dma, port) = value;
        return true;
    }
    if (!find_register(port, &controller, &number)) {
        return false;
    }
    if (number < REGISTER_STATUS) {
        write_word(dma, controller, number, value);
    } else {
        write_control(dma, controller, number, value);
    }

    return true;
}

uint32_t dma_take(Dma *dma, uint32_t channel, uint32_t way, uint32_t wanted, uint32_t *address_out)
{
    DmaChannel *from = &dma->channels[channel % DMA_CHANNELS];
    bool words = channel >= CASCADE_CHANNEL;
    uint32_t left = (uint32_t) from->count + 1U;
    uint32_t taken = wanted;

    if (from->masked || ((from->mode >> MODE_WAY_SHIFT) & MODE_WAY_BITS) != way || wanted == 0) {
        return 0;
    }
    if (words) {
        *address_out = ((from->page & 0xFEU) * PAGE_TRANSFERS) | ((uint32_t) from->address * 2U);
    } else {
        *address_out = (from->page * PAGE_TRANSFERS) | from->address;
    }
    if (taken > left) {
        taken = left;
    }
    if ((from->mode & MODE_DOWN) != 0) {
        /* Backwards, one at a time: hardly any program does. */
        taken = 1;
        from->address--;
    } else {
        if (taken > PAGE_TRANSFERS - from->address) {
            taken = PAGE_TRANSFERS - from->address;
        }
        from->address = (uint16_t) (from->address + taken);
    }
    from->count = (uint16_t) (from->count - taken);

    if (taken == left) {
        from->ended = true;
        if ((from->mode & MODE_AGAIN) != 0) {
            from->address = from->base_address;
            from->count = from->base_count;
        } else {
            from->masked = true;
        }
    }

    return taken;
}
