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

/* How the mouse is asked to report: 3 is 8 counts a millimetre, and 40 reports a second. */
#define I8042_MOUSE_RESOLUTION 3U
#define I8042_MOUSE_RATE 40U

typedef uint32_t (*i8042_clock_t)(void);

typedef struct
{
    bool controller;
    bool keyboard;
    bool mouse;
    /* What the mouse says it is set to, once it has been set up. */
    uint8_t mouse_resolution;
    uint8_t mouse_rate;
} I8042Devices;

/**
 * @brief Bring up the PS/2 controller and whichever of its two devices answer
 *
 * The keyboard is left sending scan code set 1 through the controller's
 * translation, the mouse sending standard packets as Windows 95's driver
 * asks for them (ADR-631), and each open line's top
 * half decoding into the ring (ADR-081). A device that does not answer keeps
 * its line masked.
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
