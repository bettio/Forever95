/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The PC's DMA controllers (dma.c): their ports as a program writes and reads
 * them, a byte at a time, and what a card is given: bytes and words, a block
 * piece by piece, one that starts itself again, the ends of a block and of a
 * page, and nothing from a channel that is masked or goes the other way.
 */
#include "host_test.h"

#include <string.h>

#include "dma.h"

/* A program's modes: one block, block after block; from memory, into it; backwards. */
#define ONCE_FROM_MEMORY 0x48U
#define AGAIN_FROM_MEMORY 0x58U
#define ONCE_TO_MEMORY 0x44U
#define BACKWARDS 0x68U

/* Each channel's address port, its count's, and its page register's. */
static const uint16_t address_ports[DMA_CHANNELS] = {0x00, 0x02, 0x04, 0x06,
                                                     0xC0, 0xC4, 0xC8, 0xCC};
static const uint16_t count_ports[DMA_CHANNELS] = {0x01, 0x03, 0x05, 0x07, 0xC2, 0xC6, 0xCA, 0xCE};
static const uint16_t page_ports[DMA_CHANNELS] = {0x87, 0x83, 0x81, 0x82, 0x8F, 0x8B, 0x89, 0x8A};

static Dma dma;

static uint8_t in(uint16_t port)
{
    uint8_t value = 0;

    host_expect("a port of the controllers'", dma_has_port(port));
    host_expect("which is read", dma_port_in(&dma, port, &value));

    return value;
}

static void out(uint16_t port, uint8_t value)
{
    host_expect("a port of the controllers'", dma_port_out(&dma, port, value));
}

static void start(void)
{
    memset(&dma, 0xA5, sizeof(dma));
    dma_start(&dma);
}

static uint16_t register_of(uint32_t channel, uint16_t first, uint16_t second)
{
    return channel < 4 ? first : second;
}

static void write_word(uint32_t channel, uint16_t port, uint16_t value)
{
    out(register_of(channel, 0x0C, 0xD8), 0);
    out(port, (uint8_t) value);
    out(port, (uint8_t) (value >> 8));
}

static uint16_t read_word(uint32_t channel, uint16_t port)
{
    uint8_t low;

    out(register_of(channel, 0x0C, 0xD8), 0);
    low = in(port);

    return (uint16_t) (low | ((uint32_t) in(port) << 8));
}

/* What a program does before it starts its card. */
static void set_up(uint32_t channel, uint8_t mode, uint8_t page, uint16_t address, uint16_t count)
{
    out(register_of(channel, 0x0A, 0xD4), (uint8_t) (4U | (channel & 3U)));
    out(register_of(channel, 0x0B, 0xD6), (uint8_t) (mode | (channel & 3U)));
    write_word(channel, address_ports[channel], address);
    write_word(channel, count_ports[channel], (uint16_t) (count - 1U));
    out(page_ports[channel], page);
    out(register_of(channel, 0x0A, 0xD4), (uint8_t) (channel & 3U));
}

static void expect_take(const char *what, uint32_t channel, uint32_t way, uint32_t wanted,
                        uint32_t count, uint32_t address)
{
    uint32_t at = 0xFFFFFFFFU;

    host_expect_u32(what, dma_take(&dma, channel, way, wanted, &at), count);
    host_expect_u32("and where", at, address);
}

static void expect_none(const char *what, uint32_t channel, uint32_t way)
{
    uint32_t at = 0;

    host_expect_u32(what, dma_take(&dma, channel, way, 16, &at), 0);
}

static void test_ports(void)
{
    uint8_t value = 0;

    start();
    for (uint32_t i = 0; i < DMA_CHANNELS; i++) {
        write_word(i, address_ports[i], (uint16_t) (0x1201U + i * 0x1111U));
        write_word(i, count_ports[i], (uint16_t) (0x8102U + i * 0x1111U));
        out(page_ports[i], (uint8_t) (0x10U + i));
    }
    for (uint32_t i = 0; i < DMA_CHANNELS; i++) {
        host_expect_u32("a channel's address", read_word(i, address_ports[i]),
                        0x1201U + i * 0x1111U);
        host_expect_u32("its count", read_word(i, count_ports[i]), 0x8102U + i * 0x1111U);
        host_expect_u32("its page", in(page_ports[i]), 0x10U + i);
    }
    /* Low and high by turns, for either controller's registers alone. */
    out(0x0C, 0);
    out(0xD8, 0);
    host_expect_u32("a low byte", in(0x02), 0x12);
    host_expect_u32("another register's high byte then", in(0x03), 0x92);
    host_expect_u32("the second controller has turns of its own", in(0xC4), 0x56);
    host_expect_u32("the first one's low again", in(0x02), 0x12);
    out(0x0C, 0);
    host_expect_u32("and low once more when it is told", in(0x02), 0x12);

    /* The page registers of no channel keep their byte, each its own. */
    out(0x84, 0x44);
    out(0x85, 0x55);
    out(0x8C, 0xCC);
    host_expect_u32("a spare page register", in(0x84), 0x44);
    host_expect_u32("the next one", in(0x85), 0x55);
    host_expect_u32("one in the second row", in(0x8C), 0xCC);
    host_expect("the POST's port is not theirs", !dma_has_port(0x80) &&
                                                     !dma_port_in(&dma, 0x80, &value) &&
                                                     !dma_port_out(&dma, 0x80, 0));
    host_expect("nor is an odd port of the second's",
                !dma_has_port(0xC1) && !dma_port_out(&dma, 0xC1, 0));
    host_expect("nor what is past them", !dma_has_port(0x10) && !dma_has_port(0x90) &&
                                             !dma_has_port(0xE0) &&
                                             !dma_port_in(&dma, 0x20, &value));
}

static void test_bytes(void)
{
    start();
    set_up(1, ONCE_FROM_MEMORY, 0x03, 0x1000, 300);
    expect_take("a piece of the block", 1, DMA_FROM_MEMORY, 100, 100, 0x31000);
    host_expect_u32("the address moves on", read_word(1, 0x02), 0x1064);
    host_expect_u32("the count goes down", read_word(1, 0x03), 199);
    host_expect_u32("the block has not ended", in(0x08), 0x00);
    expect_take("the rest, and no more", 1, DMA_FROM_MEMORY, 1000, 200, 0x31064);
    host_expect_u32("the count is past 0", read_word(1, 0x03), 0xFFFF);
    host_expect_u32("the channel has ended", in(0x08), 0x02);
    host_expect_u32("which is said once", in(0x08), 0x00);
    expect_none("it has masked itself", 1, DMA_FROM_MEMORY);
    out(0x0A, 1);
    expect_take("let on, it goes on from there", 1, DMA_FROM_MEMORY, 16, 16, 0x3112C);
}

static void test_again(void)
{
    start();
    set_up(1, AGAIN_FROM_MEMORY, 0x03, 0x1000, 256);
    expect_take("a whole block", 1, DMA_FROM_MEMORY, 256, 256, 0x31000);
    host_expect_u32("it is as it was set", read_word(1, 0x02), 0x1000);
    host_expect_u32("and its count", read_word(1, 0x03), 255);
    host_expect_u32("it has ended all the same", in(0x08), 0x02);
    expect_take("the block again", 1, DMA_FROM_MEMORY, 100, 100, 0x31000);
    expect_take("to its end", 1, DMA_FROM_MEMORY, 200, 156, 0x31064);
    expect_take("and again", 1, DMA_FROM_MEMORY, 10, 10, 0x31000);
}

static void test_words(void)
{
    start();
    /* The page's lowest bit is not looked at; the address counts words. */
    set_up(5, ONCE_FROM_MEMORY, 0x05, 0x8000, 0x10);
    expect_take("words", 5, DMA_FROM_MEMORY, 4, 4, 0x50000);
    expect_take("the words after them", 5, DMA_FROM_MEMORY, 100, 12, 0x50008);
    host_expect_u32("the second controller has its own status", in(0xD0), 0x02);
    host_expect_u32("the first one none", in(0x08), 0x00);
    set_up(7, ONCE_FROM_MEMORY, 0x04, 0xFFF0, 0x20);
    expect_take("up to the page's end", 7, DMA_FROM_MEMORY, 100, 0x10, 0x5FFE0);
    expect_take("then from its start", 7, DMA_FROM_MEMORY, 100, 0x10, 0x40000);
}

static void test_page_end(void)
{
    start();
    set_up(3, ONCE_FROM_MEMORY, 0x07, 0xFF80, 0x100);
    expect_take("up to the page's end", 3, DMA_FROM_MEMORY, 0x100, 0x80, 0x7FF80);
    expect_take("then from its start", 3, DMA_FROM_MEMORY, 0x100, 0x80, 0x70000);
    host_expect_u32("the block's end", in(0x08), 0x08);
    /* 64 KB is the most a channel is set to. */
    set_up(0, ONCE_FROM_MEMORY, 0x02, 0x0000, 0);
    expect_take("a whole page", 0, DMA_FROM_MEMORY, 0x20000, 0x10000, 0x20000);
}

static void test_ways(void)
{
    uint32_t at;

    start();
    set_up(1, ONCE_TO_MEMORY, 0x03, 0x1000, 32);
    expect_none("not from memory", 1, DMA_FROM_MEMORY);
    expect_take("into it", 1, DMA_TO_MEMORY, 32, 32, 0x31000);
    set_up(2, ONCE_FROM_MEMORY, 0x03, 0x1000, 32);
    expect_none("not into memory", 2, DMA_TO_MEMORY);
    host_expect_u32("nothing asked for", dma_take(&dma, 2, DMA_FROM_MEMORY, 0, &at), 0);
    set_up(1, BACKWARDS, 0x03, 0x1000, 2);
    expect_take("backwards", 1, DMA_FROM_MEMORY, 2, 1, 0x31000);
    expect_take("one by one", 1, DMA_FROM_MEMORY, 2, 1, 0x30FFF);
    host_expect_u32("to the end", in(0x08), 0x02);
}

static void test_masks(void)
{
    start();
    for (uint32_t i = 0; i < DMA_CHANNELS; i++) {
        host_expect("at power-on every channel is masked but the second controller's first",
                    dma.channels[i].masked == (i != 4));
    }
    set_up(1, ONCE_FROM_MEMORY, 0, 0, 16);
    out(0x0F, 0x0D);
    host_expect("all four masks at once", dma.channels[0].masked && !dma.channels[1].masked &&
                                              dma.channels[2].masked && dma.channels[3].masked);
    out(0x0E, 0);
    host_expect("and all let through", !dma.channels[0].masked && !dma.channels[3].masked);
    expect_take("the first ends", 1, DMA_FROM_MEMORY, 16, 16, 0);
    (void) in(0x02);
    out(0x0D, 0);
    host_expect("the controller cleared: masked, none ended, the low byte next",
                dma.channels[0].masked && dma.channels[1].masked && in(0x08) == 0 &&
                    !dma.high_next[0]);
    host_expect("the other one is not", !dma.channels[4].masked);
}

/* A channel moves on between the two bytes of a read, which are still of one moment. */
static void test_whole_reads(void)
{
    uint8_t low;

    start();
    set_up(1, ONCE_FROM_MEMORY, 0x03, 0x10FF, 0x1000);
    low = in(0x02);
    expect_take("a byte moves", 1, DMA_FROM_MEMORY, 1, 1, 0x310FF);
    host_expect_u32("the word as its low byte was read", low | ((uint32_t) in(0x02) << 8), 0x10FF);
    host_expect_u32("and now", read_word(1, 0x02), 0x1100);
}

void test_vmhost_dma(void)
{
    test_ports();
    test_bytes();
    test_again();
    test_words();
    test_page_end();
    test_ways();
    test_masks();
    test_whole_reads();
}
