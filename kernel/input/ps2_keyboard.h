/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _PS2_KEYBOARD_H_
#define _PS2_KEYBOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#include "input_event.h"

/*
 * Scan code set 1, which is what the 8042 hands over with translation on
 * whatever set the keyboard itself speaks (ADR-081). One byte in at a time;
 * a key comes out once its sequence is complete. The decoder knows no port
 * and no interrupt, so it runs the same in a top half and on the host.
 */
typedef enum
{
    Ps2KeyboardIdle,
    Ps2KeyboardAfterE0,
    Ps2KeyboardInE1,
} ps2_keyboard_state_t;

typedef struct
{
    ps2_keyboard_state_t state;
    uint8_t e1_bytes[2];
    uint8_t e1_len;
    uint8_t modifiers;
    /* Prefixes cut short by something that could not follow them. */
    uint32_t resyncs;
    /* Complete codes that name no key this decoder knows. */
    uint32_t unknown;
} Ps2Keyboard;

typedef enum
{
    Ps2KeyboardNothing,
    Ps2KeyboardKey,
} ps2_keyboard_result_t;

/**
 * @brief Start between sequences, with no modifier held
 */
void ps2_keyboard_init(Ps2Keyboard *keyboard);

/**
 * @brief Take one byte from the keyboard
 *
 * @param out Filled when a key is returned; its modifiers are those held
 *            after this key
 * @return Ps2KeyboardKey when the byte completed one
 */
ps2_keyboard_result_t ps2_keyboard_feed(Ps2Keyboard *keyboard, uint8_t byte, InputKeyEvent *out);

#ifdef __cplusplus
}
#endif

#endif /* _PS2_KEYBOARD_H_ */
