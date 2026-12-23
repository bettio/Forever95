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

    ps2_mouse_init(&mouse, false);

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

    ps2_mouse_init(&mouse, false);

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

    ps2_mouse_init(&mouse, false);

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

    ps2_mouse_init(&mouse, false);

    host_expect_u32("a press and a move", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect_u32("two bytes dropped", mouse.desyncs, 2);
    host_expect("the press", is_button(0, InputButtonLeft, true));
    host_expect("the move", is_move(1, 3, 0));
}

static void test_repeated(void)
{
    static const uint8_t packet[] = {0x08, 0x01, 0x01};
    bool all = true;

    ps2_mouse_init(&mouse, false);

    for (uint32_t i = 0; i < 100; i++) {
        if (feed(packet, sizeof(packet)) != 1 || !is_move(0, 1, -1)) {
            all = false;
        }
    }

    host_expect("a hundred identical moves", all);
    host_expect_u32("never out of step", mouse.desyncs, 0);
}

static bool is_wheel(size_t at, int32_t turn)
{
    return events[at].type == InputPointerWheel && events[at].u.wheel.turn == turn;
}

static void test_wheel(void)
{
    /*
     * A notch away from the hand and one towards it; the most either way; then
     * the left button, three notches and a move in one packet; then nothing.
     */
    static const uint8_t bytes[] = {0x08, 0x00, 0x00, 0xFF, 0x08, 0x00, 0x00, 0x01,
                                    0x08, 0x00, 0x00, 0x80, 0x08, 0x00, 0x00, 0x7F,
                                    0x09, 0x02, 0x00, 0xFD, 0x09, 0x00, 0x00, 0x00};

    ps2_mouse_init(&mouse, true);

    host_expect_u32("seven events", (uint32_t) feed(bytes, sizeof(bytes)), 7);
    host_expect("a notch away", is_wheel(0, 120));
    host_expect("a notch near", is_wheel(1, -120));
    host_expect("the most away", is_wheel(2, 128 * 120));
    host_expect("the most near", is_wheel(3, -127 * 120));
    host_expect("a button before the wheel", is_button(4, InputButtonLeft, true));
    host_expect("the wheel before the move", is_wheel(5, 360));
    host_expect("the move last", is_move(6, 2, 0));
    host_expect_u32("never out of step", mouse.desyncs, 0);
}

static void test_wheel_resync(void)
{
    /* A packet's last byte alone, then one whose last byte could start a packet. */
    static const uint8_t bytes[] = {0x01, 0x08, 0x01, 0x00, 0xFF, 0x08, 0x02, 0x00, 0x00};

    ps2_mouse_init(&mouse, true);

    host_expect_u32("a turn and two moves", (uint32_t) feed(bytes, sizeof(bytes)), 3);
    host_expect_u32("one byte dropped", mouse.desyncs, 1);
    host_expect("the turn", is_wheel(0, 120));
    host_expect("the moves", is_move(1, 1, 0) && is_move(2, 2, 0));
}

/*
 * A mouse to be set up: what it has, what it was left as, and what it makes of
 * the bytes it is told. A PS/2 mouse's own rules, for the kinds QEMU has none of.
 */
typedef struct
{
    bool present;
    bool has_wheel;
    /* It takes no rate but its own ones, up to 100. */
    bool refuses_rates;
    bool hides_status;
    uint8_t id;
    uint8_t rate;
    uint8_t resolution;
    bool reports;
    /* The setting whose value comes next, or 0; and how many of the wheel's rates came in a row. */
    uint8_t setting;
    uint32_t knocked;
    uint8_t says[4];
    uint32_t says_count;
    uint32_t resets;
    uint32_t drops;
} PlayedMouse;

static void played_says(PlayedMouse *played, uint8_t byte)
{
    played->says[played->says_count++] = byte;
}

static void played_defaults(PlayedMouse *played)
{
    played->rate = 100;
    played->resolution = 2;
    played->reports = false;
}

static bool played_value(PlayedMouse *played, uint8_t value)
{
    static const uint8_t knock[] = {200, 100, 80};
    uint8_t setting = played->setting;

    played->setting = 0;
    if (setting == 0xE8) {
        played->resolution = value;
        return true;
    }
    if (played->refuses_rates && value > 100) {
        return false;
    }
    played->rate = value;
    played->knocked = value == knock[played->knocked] ? played->knocked + 1U : 0;
    if (played->knocked == sizeof(knock)) {
        played->knocked = 0;
        if (played->has_wheel) {
            played->id = 3;
        }
    }

    return true;
}

static bool played_tell(void *context, uint8_t byte)
{
    PlayedMouse *played = (PlayedMouse *) context;

    if (!played->present) {
        return false;
    }
    if (played->setting != 0) {
        return played_value(played, byte);
    }

    switch (byte) {
    case 0xE8:
    case 0xF3:
        played->setting = byte;
        return true;
    case 0xE9:
        if (!played->hides_status) {
            played_says(played, 0);
            played_says(played, played->resolution);
            played_says(played, played->rate);
        }
        return true;
    case 0xF2:
        played_says(played, played->id);
        return true;
    case 0xF4:
        played->reports = true;
        return true;
    case 0xF6:
        played_defaults(played);
        return true;
    case 0xFF:
        played_defaults(played);
        played->id = 0;
        played->resets++;
        played_says(played, 0xAA);
        played_says(played, 0);
        return true;
    default:
        return false;
    }
}

/* What it says of its own test is only heard by who waits for it. */
static bool played_hear(void *context, uint8_t *out, bool slowly)
{
    PlayedMouse *played = (PlayedMouse *) context;

    if (played->says_count == 0 || (played->says[0] == 0xAA && !slowly)) {
        return false;
    }
    *out = played->says[0];
    played->says_count--;
    for (uint32_t i = 0; i < played->says_count; i++) {
        played->says[i] = played->says[i + 1];
    }

    return true;
}

static void played_drop(void *context)
{
    PlayedMouse *played = (PlayedMouse *) context;

    played->says_count = 0;
    played->drops++;
}

static Ps2MouseSetUp started;

static bool start(PlayedMouse *played)
{
    Ps2MousePort port = {played_tell, played_hear, played_drop, played};

    return ps2_mouse_start(&port, &started);
}

/* As Windows 95's driver leaves it: 8 counts a millimetre, 40 reports a second, reporting. */
static bool is_set_up(const PlayedMouse *played)
{
    return played->resolution == 3 && played->rate == 40 && played->reports &&
           played->says_count == 0;
}

static void test_start(void)
{
    PlayedMouse plain = {.present = true};
    PlayedMouse wheeled = {.present = true, .has_wheel = true};
    PlayedMouse left = {.present = true, .has_wheel = true, .id = 4};
    PlayedMouse older = {.present = true, .refuses_rates = true};
    PlayedMouse silent = {.present = true, .has_wheel = true, .hides_status = true};
    PlayedMouse none = {.present = false};

    host_expect("a mouse without a wheel starts", start(&plain) && is_set_up(&plain));
    host_expect("and has none", !started.wheel && plain.id == 0);
    host_expect("and says what it is set to", started.resolution == 3 && started.rate == 40);
    host_expect("with no reset", plain.resets == 0);

    host_expect("one with a wheel starts", start(&wheeled) && is_set_up(&wheeled));
    host_expect("and sends its turns", started.wheel && wheeled.id == 3 && wheeled.resets == 0);

    host_expect("one left sending other packets starts", start(&left) && is_set_up(&left));
    host_expect("after a reset", left.resets == 1 && started.wheel && left.id == 3);

    host_expect("one that takes no such rate starts", start(&older) && is_set_up(&older));
    host_expect("without a wheel", !started.wheel);

    host_expect("one that does not say how it is set starts", start(&silent) && silent.reports);
    host_expect("with its wheel", started.wheel && started.resolution == 0 && started.rate == 0);
    host_expect_u32("and nothing left of what it says", silent.drops, 1);

    host_expect("no mouse, no start", !start(&none) && !started.wheel);
}

void test_ps2_mouse(void)
{
    test_motion();
    test_overflow();
    test_buttons();
    test_resync();
    test_repeated();
    test_wheel();
    test_wheel_resync();
    test_start();
}
