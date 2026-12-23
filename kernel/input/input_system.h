/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_SYSTEM_H_
#define _INPUT_SYSTEM_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>

#include "input_ring.h"

/**
 * @brief The ring every input driver on this machine pushes into
 *
 * For code that runs with interrupts off: the drivers' setup, their top
 * halves and the controller. A thread's kernel code goes through
 * input_system_push() and input_system_pop() instead. Asked for with
 * interrupts on, it panics: a top half could push between two of the
 * caller's steps (ADR-353).
 */
InputRing *input_system_ring(void);

/**
 * @brief Add an event to the ring, as one step against the drivers' top halves
 *
 * @param event What to add
 * @return false when the ring was full and the event was dropped
 */
bool input_system_push(const InputEvent *event);

/**
 * @brief Take the ring's oldest event, as one step against the drivers' top halves
 *
 * @param out Where the event goes
 * @return false when the ring was empty
 */
bool input_system_pop(InputEvent *out);

/**
 * @brief Say whether this machine's mouse has a wheel, once, as it starts
 */
void input_system_set_wheel(bool present);

/**
 * @brief Whether it has one
 */
bool input_system_has_wheel(void);

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_SYSTEM_H_ */
