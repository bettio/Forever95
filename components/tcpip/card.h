/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _CARD_H_
#define _CARD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_info.h"

/*
 * The network process's side of its card's driver (forever95/net_info.h,
 * ADR-691 and 699): the rings, the buffers, and a driver that may end and
 * start again. All of it runs in the stack's main function, but for
 * card_place() and card_send(), which the stack calls whenever it has a frame.
 */

/* Where the start list puts the regions the two share, here and for the card. */
typedef struct
{
    uintptr_t shared_at;
    uintptr_t rx_data_at;
    uintptr_t rx_data_paddr;
    uintptr_t tx_data_at;
    uintptr_t tx_data_paddr;
} CardRegions;

typedef struct
{
    /* A frame came. */
    void (*received)(const uint8_t *frame, uint32_t length);
    /* There is a link now, or none. */
    void (*link)(bool there);
    /* There are places for frames again, after card_place() had none. */
    void (*ready)(void);
    void (*notify_driver)(uint32_t channel);
} CardClient;

/**
 * @brief Begin with the card, whose driver has started before this
 *
 * @return The card's page, or NULL when the machine has none
 */
const NetInfo *card_start(const CardRegions *regions, const CardClient *client);

/**
 * @brief Take what the driver has, and tell the client
 *
 * @return Whether there may be more at once: it stops after some frames, for others to go on
 */
bool card_serve(void);

/**
 * @brief Which frames to take beside the card's own and everybody's, NET_WANTS_*
 */
void card_want(uint32_t frames);

/**
 * @brief A place for a frame of NET_FRAME_MAX bytes, or NULL when there is none
 */
uint8_t *card_place(void);

/**
 * @brief Send the frame in the place card_place() gave last
 */
void card_send(uint32_t length);

#ifdef __cplusplus
}
#endif

#endif /* _CARD_H_ */
