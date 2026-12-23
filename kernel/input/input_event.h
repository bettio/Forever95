/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _INPUT_EVENT_H_
#define _INPUT_EVENT_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

/*
 * What an input device reports, in terms no device or window system owns
 * (ADR-080). A driver turns its protocol into these; the window system turns
 * these into messages. Neither side sees the other's vocabulary, so a USB or
 * non-PC producer can replace PS/2 without USER32 noticing.
 */
typedef enum
{
    InputKey,
    InputPointerMove,
    InputPointerButton,
    InputPointerAbsolute,
    InputPointerWheel,
} input_event_type_t;

typedef enum
{
    InputButtonLeft,
    InputButtonRight,
    InputButtonMiddle,
} input_button_t;

/*
 * A key is named by its USB HID usage on the Keyboard/Keypad page (0x07),
 * which is documented and device independent. The modifiers are HID's
 * modifier byte after this event: bit 0 left Ctrl up to bit 7 right GUI.
 */
#define INPUT_MODIFIER_LEFT_CTRL 0x01U
#define INPUT_MODIFIER_LEFT_SHIFT 0x02U
#define INPUT_MODIFIER_LEFT_ALT 0x04U
#define INPUT_MODIFIER_LEFT_GUI 0x08U
#define INPUT_MODIFIER_RIGHT_CTRL 0x10U
#define INPUT_MODIFIER_RIGHT_SHIFT 0x20U
#define INPUT_MODIFIER_RIGHT_ALT 0x40U
#define INPUT_MODIFIER_RIGHT_GUI 0x80U

typedef struct
{
    uint16_t usage;
    /* The device's own code, kept for diagnostics; 0xE0xx for an extended one. */
    uint16_t scan;
    uint8_t pressed;
    uint8_t modifiers;
} InputKeyEvent;

/* Relative motion, y growing downwards as on the screen. */
typedef struct
{
    int32_t dx;
    int32_t dy;
} InputMoveEvent;

typedef struct
{
    uint8_t button;
    uint8_t pressed;
} InputButtonEvent;

/*
 * A place on the screen whatever its size: each axis from 0 at one edge to
 * 65535 at the other, as a tablet or a program placing the pointer gives it.
 */
typedef struct
{
    uint16_t x;
    uint16_t y;
} InputAbsoluteEvent;

/*
 * A turn of the wheel, above 0 away from the hand. A notch is 120, so that a
 * wheel with finer steps can tell them, as Windows NT 4.0 counts it.
 */
#define INPUT_WHEEL_NOTCH 120

typedef struct
{
    int32_t turn;
} InputWheelEvent;

typedef struct
{
    input_event_type_t type;
    uint32_t timestamp_ticks;
    union
    {
        InputKeyEvent key;
        InputMoveEvent move;
        InputButtonEvent button;
        InputAbsoluteEvent absolute;
        InputWheelEvent wheel;
    } u;
} InputEvent;

#ifdef __cplusplus
}
#endif

#endif /* _INPUT_EVENT_H_ */
