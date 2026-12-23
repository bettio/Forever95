/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ps2_mouse.h"

#include "libk.h"

#define RESET 0xFFU
#define SET_DEFAULTS 0xF6U
#define ENABLE_REPORTING 0xF4U
#define SET_RATE 0xF3U
#define GET_ID 0xF2U
#define GET_STATUS 0xE9U
#define SET_RESOLUTION 0xE8U

/* What a mouse says once it has tested itself after a reset, before its ID. */
#define TEST_PASSED 0xAAU

/* What a mouse calls itself, by the packets it sends. */
#define ID_STANDARD 0x00U
#define ID_WHEEL 0x03U

#define BUTTONS_MASK 0x07U
#define ALWAYS_ONE 0x08U
#define X_SIGN 0x10U
#define Y_SIGN 0x20U
#define X_OVERFLOW 0x40U
#define Y_OVERFLOW 0x80U

#define BUTTONS 3U

static bool tell(const Ps2MousePort *port, uint8_t byte)
{
    return port->tell(port->context, byte);
}

static bool hear(const Ps2MousePort *port, uint8_t *out)
{
    return port->hear(port->context, out, false);
}

/* A setting and the byte that goes with it, each acknowledged. */
static bool set(const Ps2MousePort *port, uint8_t setting, uint8_t value)
{
    return tell(port, setting) && tell(port, value);
}

static bool ask_id(const Ps2MousePort *port, uint8_t *id_out)
{
    return tell(port, GET_ID) && hear(port, id_out);
}

/*
 * The mouse sending standard packets, whatever the system before this one
 * left it sending: a DOS mouse driver may have asked for others, which only a
 * reset ends.
 */
static bool make_standard(const Ps2MousePort *port)
{
    uint8_t answer;

    if (!ask_id(port, &answer)) {
        return false;
    }
    if (answer == ID_STANDARD) {
        return true;
    }

    return tell(port, RESET) && port->hear(port->context, &answer, true) && answer == TEST_PASSED &&
           hear(port, &answer) && answer == ID_STANDARD;
}

/*
 * The wheel, which Windows 95's driver does not ask for, asked for as Linux's
 * does: a mouse that has one and is told these three rates in a row calls
 * itself by another ID from then on, and sends the wheel's byte with each
 * packet. One without a wheel takes them for rates, and is given the one it is
 * to keep next.
 */
static bool ask_for_wheel(const Ps2MousePort *port)
{
    static const uint8_t rates[] = {200, 100, 80};
    uint8_t id;

    for (size_t i = 0; i < sizeof(rates); i++) {
        if (!set(port, SET_RATE, rates[i])) {
            return false;
        }
    }

    return ask_id(port, &id) && id == ID_WHEEL;
}

/*
 * Set up as Windows 95's driver sets it up (Q112's run, from QEMU's record of
 * it): 8 counts a millimetre and 40 reports a second. How many counts a
 * report holds decides which movements SPI_SETMOUSE's thresholds take
 * further, so with the mouse's own defaults, 4 and 100, the hand would have
 * to go five times as fast (PROVISIONAL: no real mouse has been heard from;
 * QEMU's keeps the numbers and does nothing with them). A mouse that takes
 * neither still points.
 */
bool ps2_mouse_start(const Ps2MousePort *port, Ps2MouseSetUp *out)
{
    uint8_t status;

    memset(out, 0, sizeof(*out));
    if (!tell(port, SET_DEFAULTS) || !make_standard(port)) {
        return false;
    }

    out->wheel = ask_for_wheel(port);
    (void) set(port, SET_RESOLUTION, PS2_MOUSE_RESOLUTION);
    (void) set(port, SET_RATE, PS2_MOUSE_RATE);
    if (!tell(port, GET_STATUS) || !hear(port, &status) || !hear(port, &out->resolution) ||
        !hear(port, &out->rate)) {
        port->drop(port->context);
    }

    return tell(port, ENABLE_REPORTING);
}

void ps2_mouse_init(Ps2Mouse *mouse, bool wheel)
{
    memset(mouse, 0, sizeof(*mouse));
    mouse->size = wheel ? PS2_MOUSE_PACKET_WHEEL : PS2_MOUSE_PACKET_STANDARD;
}

/* A 9-bit two's complement delta: eight bits in its own byte, the sign in the first. */
static int32_t delta(uint8_t low, bool negative)
{
    return negative ? (int32_t) low - 256 : (int32_t) low;
}

static size_t decode(Ps2Mouse *mouse, InputEvent out[PS2_MOUSE_EVENTS_MAX])
{
    uint8_t flags = mouse->packet[0];
    size_t count = 0;
    int32_t dx = 0;
    int32_t dy = 0;

    if ((flags & (X_OVERFLOW | Y_OVERFLOW)) != 0) {
        mouse->overflows++;
    }

    if ((flags & X_OVERFLOW) == 0) {
        dx = delta(mouse->packet[1], (flags & X_SIGN) != 0);
    }

    /* The mouse counts up as it moves away from the user; the screen counts down. */
    if ((flags & Y_OVERFLOW) == 0) {
        dy = -delta(mouse->packet[2], (flags & Y_SIGN) != 0);
    }

    uint8_t buttons = flags & BUTTONS_MASK;
    uint8_t changed = buttons ^ mouse->buttons;

    for (uint32_t button = 0; button < BUTTONS; button++) {
        uint8_t bit = (uint8_t) (1U << button);

        if ((changed & bit) == 0) {
            continue;
        }

        memset(&out[count], 0, sizeof(out[count]));
        out[count].type = InputPointerButton;
        /* The packet's order, left, right, middle, is input_button_t's. */
        out[count].u.button.button = (uint8_t) button;
        out[count].u.button.pressed = (buttons & bit) != 0 ? 1 : 0;
        count++;
    }

    mouse->buttons = buttons;

    /* The wheel's byte, signed, counts notches towards the hand. */
    if (mouse->size == PS2_MOUSE_PACKET_WHEEL && mouse->packet[3] != 0) {
        memset(&out[count], 0, sizeof(out[count]));
        out[count].type = InputPointerWheel;
        out[count].u.wheel.turn = -(int32_t) (int8_t) mouse->packet[3] * INPUT_WHEEL_NOTCH;
        count++;
    }

    if (dx != 0 || dy != 0) {
        memset(&out[count], 0, sizeof(out[count]));
        out[count].type = InputPointerMove;
        out[count].u.move.dx = dx;
        out[count].u.move.dy = dy;
        count++;
    }

    return count;
}

size_t ps2_mouse_feed(Ps2Mouse *mouse, uint8_t byte, InputEvent out[PS2_MOUSE_EVENTS_MAX])
{
    if (mouse->len == 0 && (byte & ALWAYS_ONE) == 0) {
        mouse->desyncs++;
        return 0;
    }

    mouse->packet[mouse->len++] = byte;

    if (mouse->len < mouse->size) {
        return 0;
    }

    mouse->len = 0;

    return decode(mouse, out);
}
