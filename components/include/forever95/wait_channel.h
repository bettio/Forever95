/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _FOREVER95_WAIT_CHANNEL_H_
#define _FOREVER95_WAIT_CHANNEL_H_

/*
 * Ours, beside Microkit's interface (ADR-572): a wait for one channel from
 * inside an entry point, as a driver answering a protected call waits for
 * its device's interrupt there. Microkit delivers notifications only between
 * entry points, so a driver built on its loop alone must poll its device.
 */

#include <stdbool.h>
#include <stdint.h>

/**
 * @brief Wait until @p channel notifies, for at most @p milliseconds
 *
 * The channel is one of the component's interrupts, or a channel whose other
 * end notifies it; milliseconds runs from 1 to COMPONENT_WAIT_CHANNEL_MAX.
 * Any other ends the component. Notifications on other channels stay for the
 * next wait of Microkit's loop, which then calls notified() for them, and
 * protected calls wait their turn.
 *
 * @return true when the channel notified, its notification taken; false when the time passed
 */
bool forever95_wait_channel(unsigned int channel, uint32_t milliseconds);

#endif /* _FOREVER95_WAIT_CHANNEL_H_ */
