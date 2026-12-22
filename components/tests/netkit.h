/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _NETKIT_H_
#define _NETKIT_H_

/*
 * What the tests' network clients share: a driver's client side (ADR-691),
 * one frame at a time, waiting where it has to.
 */

#include <stdbool.h>
#include <stdint.h>

#include "forever95/net_info.h"

/* What the driver says of its card and of what it did. */
extern NetInfo *netkit_info;

/**
 * @brief Say what the driver found, and give it every receive buffer
 *
 * @return false when it has no card
 */
bool netkit_open(void);

/**
 * @brief A buffer to put a frame in; NULL once the driver has told of none for five seconds
 */
uint8_t *netkit_buffer(void);

/**
 * @brief Hand a buffer of netkit_buffer's to the driver, @p length bytes of it a frame
 *
 * @param skew Bytes added to the address the driver is told, to have it refused
 */
void netkit_send_at(const uint8_t *buffer, uint32_t length, uint32_t skew);
void netkit_send(const uint8_t *buffer, uint32_t length);

/**
 * @brief Wait until the driver has given every buffer back; false once it has told of none for
 * five seconds
 */
bool netkit_all_sent(void);

/**
 * @brief The next frame received; NULL once the driver has told of none for @p milliseconds
 */
const uint8_t *netkit_receive(uint32_t *length_out, uint32_t milliseconds);

/**
 * @brief Give a received frame's buffer back to the driver
 */
void netkit_done(const uint8_t *frame);

/**
 * @brief A line of the test's log: @p what, then a number
 */
void netkit_say(const char *what, uint32_t value);

#endif /* _NETKIT_H_ */
