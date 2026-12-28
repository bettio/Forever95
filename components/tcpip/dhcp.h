/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _DHCP_H_
#define _DHCP_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * DHCP's messages (RFC 2131 and 2132) as whole Ethernet frames: a machine has
 * no address to send from when it asks for one, nor one to be answered at.
 * What to ask, and what to do with an answer, is address.c's. An address is a
 * number here, and 0 is none.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

#define DHCP_HARDWARE_SIZE 6U
#define DHCP_FRAME_SIZE 342U

/* The numbers are the messages' own. */
typedef enum
{
    DhcpNone,
    DhcpDiscover,
    DhcpOffer,
    DhcpRequest,
    DhcpDecline,
    DhcpAck,
    DhcpNak,
    DhcpRelease
} dhcp_kind_t;

typedef struct
{
    dhcp_kind_t kind;
    uint32_t transaction;
    /* For how many seconds the machine has been asking. */
    uint32_t waited;
    const uint8_t *hardware;
    /* The address the machine has, which it may ask from. */
    uint32_t current;
    /* The address it is about, when it is not that one; and the server that offered it. */
    uint32_t wanted;
    uint32_t offered_by;
    /* The one server it is for, by the hardware address that leads there; 0 for all. */
    uint32_t to;
    const uint8_t *to_hardware;
} DhcpQuestion;

typedef struct
{
    dhcp_kind_t kind;
    uint32_t transaction;
    /* Who answers, by its own word, and the hardware address its frame came from. */
    uint32_t server;
    uint8_t server_hardware[DHCP_HARDWARE_SIZE];
    uint32_t address;
    uint32_t mask;
    uint32_t gateway;
    uint32_t name_servers[NET_NAME_SERVERS];
    /* Whatever characters came, with a 0 behind them. */
    char domain[NET_NAME_SIZE];
    /*
     * In seconds, 0 for what it does not say: how long it is lent, and when
     * to ask the same server again, and any. A lease without an end is all
     * ones, 136 years.
     */
    uint32_t lease;
    uint32_t renew_after;
    uint32_t rebind_after;
} DhcpAnswer;

void dhcp_write(uint8_t frame[DHCP_FRAME_SIZE], const DhcpQuestion *question);

/**
 * @brief Whether a frame goes to the port DHCP answers to, whatever is in it
 */
bool dhcp_is_answer(const uint8_t *frame, uint32_t length);

/**
 * @brief Read an answer to this machine
 *
 * @return false for one that is another's, or not whole. The rest is as it was said: whether an
 * address makes sense is not looked at.
 */
bool dhcp_read(const uint8_t *frame, uint32_t length, const uint8_t hardware[DHCP_HARDWARE_SIZE],
               DhcpAnswer *out);

#ifdef __cplusplus
}
#endif

#endif /* _DHCP_H_ */
