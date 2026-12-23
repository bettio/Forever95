/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _HOST_LOOP_H_
#define _HOST_LOOP_H_

#include "stack.h"

/* The channel the time comes on, which the start list leaves unused. */
#define HOST_TIMER_CHANNEL 60U

/**
 * @brief Make the stack ready, from init(); it starts with the first turn, on that channel
 *
 * What the machine has bounds what the stack may hold.
 */
void host_start(const StackClient *client);

/**
 * @brief Give the stack a turn, and ask for the next, at the end of every notified()
 */
void host_loop(void);

#endif /* _HOST_LOOP_H_ */
