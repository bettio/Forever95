/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETPEER_H_
#define _NETPEER_H_

/*
 * The frames the tests' network peer answers (tools/net_peer.py): each says
 * how many times it wants to come back, and comes back with its addresses
 * swapped and each copy's number in it. Every other byte is worked out from
 * the frame's own number, so that one lost, doubled, mixed up or damaged on
 * the way shows.
 */

#include <stdbool.h>
#include <stdint.h>

/* The least that holds everything the peer and the check read. */
#define NETPEER_FRAME_MIN 24U

/**
 * @brief Make frame @p number, @p length bytes long, asking for @p copies of itself
 */
void netpeer_make(uint8_t *frame, uint32_t length, uint32_t copies, uint32_t number);

/**
 * @brief Whether a received frame is copy @p copy of frame @p number, as it was sent
 *
 * @param length The bytes it was sent with: what the wire asks for beyond them is zeros
 */
bool netpeer_came_back(const uint8_t *frame, uint32_t received, uint32_t length, uint32_t copies,
                       uint32_t number, uint32_t copy);

#endif /* _NETPEER_H_ */
