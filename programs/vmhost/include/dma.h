/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * The PC's two 8237A DMA controllers (ADR-370): eight channels, each with an
 * address, a count and a page, that a program sets up and a card then takes
 * transfers from. Nothing moves by itself: dma_take says where the next
 * transfers are and counts them as made. Portable C, with no host and no
 * memory of its own. Only DOSHOST links it.
 */

#ifndef _VMHOST_DMA_H_
#define _VMHOST_DMA_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Channels 0 to 3 move bytes, 5 to 7 words; 4 is where the first controller hangs on the second. */
#define DMA_CHANNELS 8U
#define DMA_CONTROLLERS 2U
/* The page registers' row, from 80h on. */
#define DMA_PAGES 16U

/* Which way a transfer goes, as a channel's mode has it. */
#define DMA_TO_MEMORY 1U
#define DMA_FROM_MEMORY 2U

typedef struct
{
    /* What the program wrote, which a channel that starts itself again returns to. */
    uint16_t base_address;
    uint16_t base_count;
    /* The next transfer's, and how many come after it: FFFFh once all are made. */
    uint16_t address;
    uint16_t count;
    uint8_t page;
    uint8_t mode;
    bool masked;
    /* It has made all its transfers since the status was last read. */
    bool ended;
} DmaChannel;

typedef struct
{
    DmaChannel channels[DMA_CHANNELS];
    /* Whether the next byte of an address or a count is its high one. */
    bool high_next[DMA_CONTROLLERS];
    /* The register whose low byte was read last, and its word then: the high byte is of that moment. */
    uint8_t read_from[DMA_CONTROLLERS];
    uint16_t read[DMA_CONTROLLERS];
    /* What the page registers of no channel were given, which is all they do. */
    uint8_t spare[DMA_PAGES];
} Dma;

/** @brief The controllers as a PC's start-up leaves them: every channel masked but the fourth */
void dma_start(Dma *dma);

/** @brief Whether a port is one of the controllers', their page registers' too */
bool dma_has_port(uint16_t port);

/** @brief Read one of the controllers' ports: false when the port is none of them */
bool dma_port_in(Dma *dma, uint16_t port, uint8_t *value_out);

/** @brief Write one of the controllers' ports: false when the port is none of them */
bool dma_port_out(Dma *dma, uint16_t port, uint8_t value);

/**
 * @brief A device on @p channel moves up to @p wanted bytes or words
 *
 * A channel that ends starts itself again or masks itself, as its mode has it.
 *
 * @param way DMA_TO_MEMORY or DMA_FROM_MEMORY, the device's
 * @param address_out The first one's place in memory, in bytes; the others follow it
 * @return How many: fewer at the end of the channel's block or of its page, 0 when
 *         the channel is masked or set up the other way
 */
uint32_t dma_take(Dma *dma, uint32_t channel, uint32_t way, uint32_t wanted, uint32_t *address_out);

#ifdef __cplusplus
}
#endif

#endif /* _VMHOST_DMA_H_ */
