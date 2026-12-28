/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _ADDRESS_H_
#define _ADDRESS_H_

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Where the machine's IPv4 address comes from (ADR-700): a DHCP server lends it
 * one (RFC 2131); or, while none does, the machine takes one of 169.254.x.x by
 * itself (RFC 3927); or somebody typed one in. Before any of them is used the
 * others on the network are asked whether they have it, and it is watched from
 * then on (RFC 5227).
 *
 * Neither the stack nor the card is known here: frames and the time go in,
 * frames and an address come out. An IPv6 address comes about in other ways,
 * which would be a part of their own beside this one.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_protocol.h"

typedef struct
{
    /* A whole frame to send. One there is no place for is lost, as on any network. */
    void (*send)(const uint8_t *frame, uint32_t length);
    /* In nanoseconds, by a clock that never goes back. */
    uint64_t (*now)(void);
    /* A number below this one that nobody can tell beforehand. */
    uint32_t (*random)(uint32_t below);
    /* address_in_use() or address_was_taken() has something else to say. */
    void (*changed)(void);
    /* The machine with this hardware address has an address that this one had, or was to have. */
    void (*taken)(const NetAddress *address, const uint8_t *hardware);
} AddressClient;

/**
 * @brief Begin, with no link yet and an address to be got from the network
 *
 * @param hardware The card's own, copied
 */
void address_start(const uint8_t *hardware, const AddressClient *client);

/**
 * @brief The cable is in, or out
 *
 * The address stays while it is out. When it is back it may lead to another
 * network, so the server is asked again.
 */
void address_link(bool there);

/**
 * @brief Look at a frame that came
 *
 * @return true when it was for this part alone, and not for the stack
 */
bool address_frame(const uint8_t *frame, uint32_t length);

/**
 * @brief Do what is due, after frames, a change or the time it said
 *
 * @return When to call it again, by the client's clock, or UINT64_MAX
 */
uint64_t address_serve(void);

/**
 * @brief Where the address is to come from
 *
 * Asking for a lease again, with one there, renews it. One that is not wanted
 * any more is given back.
 *
 * @param from NET_FROM_LEASE, NET_FROM_FIXED or NET_FROM_NOWHERE
 * @param to What to use, for NET_FROM_FIXED; for NET_FROM_LEASE, what of the gateway, the name
 * servers and the domain goes before the server's word, each empty where that one's does
 * @return 0 or a NET_ERROR_*
 */
uint32_t address_configure(uint32_t from, const NetConfiguration *to);

/**
 * @brief The address in use, and what goes with it
 *
 * @param[out] out All 0 when there is none
 * @return Where it is from, NET_FROM_*
 */
uint32_t address_in_use(NetConfiguration *out);

/**
 * @brief Who lent the address in use, and how it stands with that
 *
 * @param[out] lender Of the family 0 for an address that nobody lent, whose numbers are 0
 * @param[out] past For how many seconds it has been lent
 * @param[out] left For how many it still is, NET_LENT_FOR_EVER where it has no end
 */
void address_lent(NetAddress *lender, uint32_t *past, uint32_t *left);

/**
 * @brief Whether an address is to come, while none is in use
 */
bool address_sought(void);

/**
 * @brief Whether the network is being asked for one, in use or not
 */
bool address_asking(void);

/**
 * @brief Whether the address typed in is another machine's, and so not used
 *
 * It is tried again when the cable has been out.
 */
bool address_was_taken(void);

#ifdef __cplusplus
}
#endif

#endif /* _ADDRESS_H_ */
