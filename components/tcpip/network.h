/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETWORK_H_
#define _NETWORK_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "card.h"
#include "forever95/net_protocol.h"

/*
 * The machine on its network: the card, given to the stack (ADR-699), and the
 * address it has there (ADR-700). It runs in the stack's main function.
 */

typedef struct
{
    void (*notify_driver)(uint32_t channel);
    /* network_state(), network_error() or something else of the status has changed. */
    void (*changed)(void);
} NetworkClient;

/**
 * @brief Begin with the machine's card
 *
 * @param regions Where the driver's are, or NULL for a network of this machine alone
 */
void network_start(const CardRegions *regions, const NetworkClient *client);

/**
 * @brief Move the frames there are, and do what is due
 *
 * @return When there is more to do, by host_time()'s clock: 0 for at once, UINT64_MAX for when
 * something comes
 */
uint64_t network_serve(void);

/**
 * @brief The network's own state: NET_STATE_CONNECTED, NET_STATE_CONNECTING or NET_STATE_FAILED
 */
uint32_t network_state(void);

/**
 * @brief The NET_ERROR_* that keeps the machine from the address it was given, or 0
 */
uint32_t network_error(void);

void network_status(NetStatus *out);

/**
 * @brief Whether there is a card, whose network a program can have a card of its own on
 * (own_card.h)
 */
bool network_has_card(void);

/**
 * @brief Where the machine's address is to come from
 *
 * @param from NET_FROM_*
 * @param to What to use, for NET_FROM_FIXED
 * @return 0 or a NET_ERROR_*
 */
uint32_t network_configure(uint32_t from, const NetConfiguration *to);

#ifdef __cplusplus
}
#endif

#endif /* _NETWORK_H_ */
