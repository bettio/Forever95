/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ps2_mouse.h"

#include <stdbool.h>

#include "libk.h"

#define BUTTONS_MASK 0x07U
#define ALWAYS_ONE 0x08U
#define X_SIGN 0x10U
#define Y_SIGN 0x20U
#define X_OVERFLOW 0x40U
#define Y_OVERFLOW 0x80U

#define BUTTONS 3U

void ps2_mouse_init(Ps2Mouse *mouse)
{
    memset(mouse, 0, sizeof(*mouse));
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

    if (mouse->len < PS2_MOUSE_PACKET_SIZE) {
        return 0;
    }

    mouse->len = 0;

    return decode(mouse, out);
}
