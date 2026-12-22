/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stddef.h>

#include "ps2_mouse.h"

#define MAX_EVENTS 16

static Ps2Mouse mouse;
static InputEvent events[MAX_EVENTS];

static size_t feed(const uint8_t *bytes, size_t len)
{
    size_t count = 0;

    for (size_t i = 0; i < len; i++) {
        InputEvent out[PS2_MOUSE_EVENTS_MAX];
        size_t got = ps2_mouse_feed(&mouse, bytes[i], out);

        for (size_t j = 0; j < got && count < MAX_EVENTS; j++) {
            events[count++] = out[j];
        }
    }

    return count;
}

static bool is_move(size_t at, int32_t dx, int32_t dy)
{
    return events[at].type == InputPointerMove && events[at].u.move.dx == dx &&
           events[at].u.move.dy == dy;
}

static bool is_button(size_t at, input_button_t button, bool pressed)
{
    return events[at].type == InputPointerButton && events[at].u.button.button == button &&
           events[at].u.button.pressed == pressed;
}

static void test_motion(void)
{
    /*
     * Right 5 and away from the user 3 (up the screen); then left 1 and
     * towards the user 128; then the two extremes the 9 bits can carry.
     */
    static const uint8_t bytes[] = {0x08, 0x05, 0x03, 0x38, 0xFF, 0x80,
                                    0x38, 0x00, 0xFF, 0x08, 0xFF, 0x00};

    ps2_mouse_init(&mouse);

    host_expect_u32("four moves", (uint32_t) feed(bytes, sizeof(bytes)), 4);
    host_expect("right and up", is_move(0, 5, -3));
    host_expect("left and down", is_move(1, -1, 128));
    host_expect("the most negative x, one down", is_move(2, -256, 1));
    host_expect("the most positive x", is_move(3, 255, 0));
    host_expect("a packet with no motion and no change is nothing",
                feed((const uint8_t[]) {0x08, 0x00, 0x00}, 3) == 0);
}

static void test_overflow(void)
{
    /* X overflowed, Y fine; then both; the buttons still count. */
    static const uint8_t bytes[] = {0x48, 0xFF, 0x02, 0xC9, 0x10, 0x10};

    ps2_mouse_init(&mouse);

    host_expect_u32("a move and a press", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect("only y is reported", is_move(0, 0, -2));
    host_expect("left pressed despite the overflow", is_button(1, InputButtonLeft, true));
    host_expect_u32("two overflowed packets", mouse.overflows, 2);
}

static void test_buttons(void)
{
    /* Left down; left up and right down with a move; middle down; all up. */
    static const uint8_t bytes[] = {0x09, 0x00, 0x00, 0x0A, 0x01, 0x00,
                                    0x0E, 0x00, 0x00, 0x08, 0x00, 0x00};

    ps2_mouse_init(&mouse);

    host_expect_u32("seven events", (uint32_t) feed(bytes, sizeof(bytes)), 7);
    host_expect("left down", is_button(0, InputButtonLeft, true));
    host_expect("left up before the move", is_button(1, InputButtonLeft, false));
    host_expect("and right down", is_button(2, InputButtonRight, true));
    host_expect("the move comes last", is_move(3, 1, 0));
    host_expect("middle down", is_button(4, InputButtonMiddle, true));
    host_expect("right up", is_button(5, InputButtonRight, false));
    host_expect("middle up", is_button(6, InputButtonMiddle, false));
}

static void test_resync(void)
{
    /*
     * Two bytes lost from the front of a packet: the rest cannot start one,
     * until the next real first byte. Its packet then decodes normally.
     */
    static const uint8_t bytes[] = {0x04, 0x02, 0x09, 0x03, 0x00};

    ps2_mouse_init(&mouse);

    host_expect_u32("a press and a move", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect_u32("two bytes dropped", mouse.desyncs, 2);
    host_expect("the press", is_button(0, InputButtonLeft, true));
    host_expect("the move", is_move(1, 3, 0));
}

static void test_repeated(void)
{
    static const uint8_t packet[] = {0x08, 0x01, 0x01};
    bool all = true;

    ps2_mouse_init(&mouse);

    for (uint32_t i = 0; i < 100; i++) {
        if (feed(packet, sizeof(packet)) != 1 || !is_move(0, 1, -1)) {
            all = false;
        }
    }

    host_expect("a hundred identical moves", all);
    host_expect_u32("never out of step", mouse.desyncs, 0);
}

void test_ps2_mouse(void)
{
    test_motion();
    test_overflow();
    test_buttons();
    test_resync();
    test_repeated();
}
