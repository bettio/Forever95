/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stddef.h>

#include "ps2_keyboard.h"

#define MAX_KEYS 16

static Ps2Keyboard keyboard;
static InputKeyEvent keys[MAX_KEYS];

/* Every key the bytes produce, in order. */
static size_t feed(const uint8_t *bytes, size_t len)
{
    size_t count = 0;

    for (size_t i = 0; i < len; i++) {
        InputKeyEvent key;

        if (ps2_keyboard_feed(&keyboard, bytes[i], &key) == Ps2KeyboardKey && count < MAX_KEYS) {
            keys[count++] = key;
        }
    }

    return count;
}

static bool is_key(size_t at, uint16_t usage, uint16_t scan, bool pressed, uint8_t modifiers)
{
    return keys[at].usage == usage && keys[at].scan == scan && keys[at].pressed == pressed &&
           keys[at].modifiers == modifiers;
}

static void test_letter(void)
{
    static const uint8_t bytes[] = {0x1E, 0x9E, 0x2C, 0xAC};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("four keys", (uint32_t) feed(bytes, sizeof(bytes)), 4);
    host_expect("A pressed", is_key(0, 0x04, 0x1E, true, 0));
    host_expect("A released", is_key(1, 0x04, 0x1E, false, 0));
    host_expect("Z pressed", is_key(2, 0x1D, 0x2C, true, 0));
    host_expect("Z released", is_key(3, 0x1D, 0x2C, false, 0));
}

static void test_modifiers(void)
{
    /* LShift, A, RCtrl (E0 1D), RAlt (E0 38), then everything let go. */
    static const uint8_t bytes[] = {0x2A, 0x1E, 0xE0, 0x1D, 0xE0, 0x38, 0x9E,
                                    0xAA, 0xE0, 0x9D, 0xE0, 0xB8, 0x1D, 0x9D};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("ten keys", (uint32_t) feed(bytes, sizeof(bytes)), 10);
    host_expect("left shift down", is_key(0, 0xE1, 0x2A, true, INPUT_MODIFIER_LEFT_SHIFT));
    host_expect("A with shift", is_key(1, 0x04, 0x1E, true, INPUT_MODIFIER_LEFT_SHIFT));
    host_expect(
        "right ctrl is extended",
        is_key(2, 0xE4, 0xE01D, true, INPUT_MODIFIER_LEFT_SHIFT | INPUT_MODIFIER_RIGHT_CTRL));
    host_expect(
        "right alt is extended",
        is_key(3, 0xE6, 0xE038, true,
               INPUT_MODIFIER_LEFT_SHIFT | INPUT_MODIFIER_RIGHT_CTRL | INPUT_MODIFIER_RIGHT_ALT));
    host_expect("shift up clears only shift",
                is_key(5, 0xE1, 0x2A, false, INPUT_MODIFIER_RIGHT_CTRL | INPUT_MODIFIER_RIGHT_ALT));
    host_expect("right ctrl up", is_key(6, 0xE4, 0xE01D, false, INPUT_MODIFIER_RIGHT_ALT));
    host_expect("right alt up", is_key(7, 0xE6, 0xE038, false, 0));
    host_expect("left ctrl is not right ctrl",
                is_key(8, 0xE0, 0x1D, true, INPUT_MODIFIER_LEFT_CTRL));
    host_expect("left ctrl up", is_key(9, 0xE0, 0x1D, false, 0));
}

static void test_extended(void)
{
    /* Up, Left, Right, Down; Enter against keypad Enter; Backspace. */
    static const uint8_t bytes[] = {0xE0, 0x48, 0xE0, 0xC8, 0xE0, 0x4B, 0xE0, 0x4D,
                                    0xE0, 0x50, 0x1C, 0xE0, 0x1C, 0x0E, 0x8E};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("nine keys", (uint32_t) feed(bytes, sizeof(bytes)), 9);
    host_expect("up", is_key(0, 0x52, 0xE048, true, 0));
    host_expect("up released", is_key(1, 0x52, 0xE048, false, 0));
    host_expect("left", is_key(2, 0x50, 0xE04B, true, 0));
    host_expect("right", is_key(3, 0x4F, 0xE04D, true, 0));
    host_expect("down", is_key(4, 0x51, 0xE050, true, 0));
    host_expect("enter", is_key(5, 0x28, 0x1C, true, 0));
    host_expect("keypad enter", is_key(6, 0x58, 0xE01C, true, 0));
    host_expect("backspace", is_key(7, 0x2A, 0x0E, true, 0));
    host_expect("backspace released", is_key(8, 0x2A, 0x0E, false, 0));
}

static void test_fake_shifts(void)
{
    /* Print Screen as a keyboard sends it: E0 2A E0 37, then E0 B7 E0 AA. */
    static const uint8_t bytes[] = {0xE0, 0x2A, 0xE0, 0x37, 0xE0, 0xB7, 0xE0, 0xAA};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("two keys, no shift", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect("print screen", is_key(0, 0x46, 0xE037, true, 0));
    host_expect("print screen released", is_key(1, 0x46, 0xE037, false, 0));
    host_expect_u32("nothing unknown", keyboard.unknown, 0);
}

static void test_pause(void)
{
    static const uint8_t bytes[] = {0xE1, 0x1D, 0x45, 0xE1, 0x9D, 0xC5};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("press and release", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect("pause", is_key(0, 0x48, 0xE11D, true, 0));
    host_expect("pause released", is_key(1, 0x48, 0xE11D, false, 0));
    host_expect("left ctrl untouched", keyboard.modifiers == 0);
}

static void test_malformed(void)
{
    /*
     * An E0 cut short by another E0; an E1 whose sequence breaks off at a
     * letter; an E0 followed by a code no key has; and a lone E0 at the end,
     * which must wait for the next byte rather than guess.
     */
    static const uint8_t bytes[] = {0xE0, 0xE0, 0x48, 0xE1, 0x1D, 0x1E, 0xE0, 0x7E, 0xE0};

    ps2_keyboard_init(&keyboard);

    host_expect_u32("two keys", (uint32_t) feed(bytes, sizeof(bytes)), 2);
    host_expect("up after a doubled prefix", is_key(0, 0x52, 0xE048, true, 0));
    host_expect("the letter that broke the pause", is_key(1, 0x04, 0x1E, true, 0));
    host_expect_u32("two resynchronizations", keyboard.resyncs, 2);
    host_expect_u32("one unknown", keyboard.unknown, 1);
    host_expect("still waiting after the last prefix", keyboard.state == Ps2KeyboardAfterE0);

    static const uint8_t rest[] = {0xD0};
    host_expect_u32("the truncated key completes", (uint32_t) feed(rest, sizeof(rest)), 1);
    host_expect("down released", is_key(0, 0x51, 0xE050, false, 0));
}

void test_ps2_keyboard(void)
{
    test_letter();
    test_modifiers();
    test_extended();
    test_fake_shifts();
    test_pause();
    test_malformed();
}
