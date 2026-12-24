/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _I8042_H_
#define _I8042_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "input_ring.h"
#include "ps2_keyboard.h"
#include "ps2_mouse.h"

#define I8042_KEYBOARD_IRQ 1U
#define I8042_MOUSE_IRQ 12U

typedef uint32_t (*i8042_clock_t)(void);

typedef struct
{
    bool controller;
    bool keyboard;
    bool mouse;
    /* The interrupt lines it opened, a bit each. */
    uint16_t lines;
    /* What the mouse is, when there is one, and what it says it is set to. */
    Ps2MouseSetUp mouse_set_up;
} I8042Devices;

/**
 * @brief Bring up the PS/2 controller and whichever of its two devices answer
 *
 * The keyboard is left sending scan code set 1 through the controller's
 * translation, the mouse reporting as Windows 95's driver asks it to
 * (ADR-631), its wheel too when it has one (ADR-634), and each open line's
 * top half decoding into the ring (ADR-081). A mouse that does not answer
 * keeps its line masked; a keyboard is heard all the same.
 *
 * @param ring Where decoded input goes
 * @param clock Stamps each event
 * @return Which parts answered
 */
I8042Devices i8042_init(InputRing *ring, i8042_clock_t clock);

/**
 * @brief The keyboard decoder's state, for its counters
 */
const Ps2Keyboard *i8042_keyboard(void);

/**
 * @brief The mouse decoder's state, for its counters
 */
const Ps2Mouse *i8042_mouse(void);

/**
 * @brief Bytes each device has sent through the top halves since boot
 */
uint32_t i8042_keyboard_bytes(void);
uint32_t i8042_mouse_bytes(void);

#ifdef __cplusplus
}
#endif

#endif /* _I8042_H_ */
