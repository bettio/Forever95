/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _COMPONENT_TIME_H_
#define _COMPONENT_TIME_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "component.h"

/*
 * The components' timeouts (ADR-694): each component has one at most, and
 * hears of it as a notification on the channel it asked for. A timeout is no
 * deadline of a thread's, so a run does not wait for one: a component with
 * nothing to do but to look around now and then never keeps a test from
 * ending.
 */

/**
 * @brief Have a component told on a channel, once, after a time
 *
 * Never early, and at most two ticks late. It takes the place of the timeout
 * the component is still waiting for.
 *
 * @param channel One of the component's own, which nothing else notifies
 */
void component_timeout_set(Component *component, uint32_t channel, uint32_t milliseconds);

/**
 * @brief Forget the timeout of a component that has ended
 */
void component_timeout_drop(Component *component);

/**
 * @brief Note that a timeout has come, from the timer's top half
 */
void component_timeouts_tick(uint32_t now);

/**
 * @brief Tell the components whose timeouts a tick found come
 *
 * Where the kernel serves what was left for later, interrupts off
 * (scheduler_serve_pending).
 */
void component_timeouts_serve(void);

#ifdef __cplusplus
}
#endif

#endif /* _COMPONENT_TIME_H_ */
