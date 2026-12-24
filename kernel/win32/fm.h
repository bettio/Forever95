/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef FOREVER95_FM_H
#define FOREVER95_FM_H

/**
 * @file
 * @brief The FM chip: the kernel's end of its driver (ADR-729).
 *
 * The driver offers a page with a ring of register writes. One process at a
 * time holds the chip, from its open to its close or its end, through private
 * call 0xF0F0; its writes are copied into the ring, and the kernel knows
 * nothing of what they mean. Each open finds the chip silent and reset; a
 * holder that closes it has let its last notes go and they die away, and one
 * that ends with its notes on is silenced.
 */

#include <stdbool.h>
#include <stdint.h>

#include "component.h"

/** @brief Take the driver's offer; false when a chip is offered already. */
bool fm_offer(Component *driver, ComponentRegion *region, uint32_t channel);

/** @brief The driver ended: the chip goes with it, and its holder's writes go nowhere. */
void fm_driver_ended(const Component *driver);

/** @brief A process ended: a chip it held is silenced and free. */
void fm_process_ended(const Win32Process *process);

/**
 * @brief Private call 0xF0F0 (user_startup.h's FM_OP_ operations), for the
 * current process. Answers an FM_ result; @p value is the operation's value.
 */
uint32_t fm_serve(uint32_t operation, uint32_t first, uint32_t second, uint32_t *value);

/** @brief A driver offered a chip and lives: for the tests. */
bool fm_ready(void);

/** @brief A process holds the chip: for the tests. */
bool fm_held(void);

#endif /* FOREVER95_FM_H */
