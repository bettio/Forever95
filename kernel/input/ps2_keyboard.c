/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "ps2_keyboard.h"

#include <stddef.h>
#include <stdbool.h>

#include "libk.h"

#define PREFIX_EXTENDED 0xE0U
#define PREFIX_PAUSE 0xE1U
#define BREAK_BIT 0x80U
#define CODE_MASK 0x7FU

/* The two halves of Pause, which has no break code of its own. */
#define PAUSE_MAKE_FIRST 0x1DU
#define PAUSE_MAKE_SECOND 0x45U
#define PAUSE_BREAK_FIRST 0x9DU
#define PAUSE_BREAK_SECOND 0xC5U

/*
 * The keyboard's own Shift, sent around an extended key so that software
 * reading set 1 without prefixes sees what it expects. It is no key.
 */
#define FAKE_SHIFT_LEFT 0x2AU
#define FAKE_SHIFT_RIGHT 0x36U

#define HID_PAUSE 0x48U
#define HID_FIRST_MODIFIER 0xE0U
#define HID_LAST_MODIFIER 0xE7U

#define SCAN_EXTENDED 0xE000U
#define SCAN_PAUSE 0xE11DU

/* Set 1 make codes to HID Keyboard/Keypad usages; 0 is no key. */
/* clang-format off */
static const uint8_t base_usage[0x59] = {
    [0x01] = 0x29, /* Escape */
    [0x02] = 0x1E, [0x03] = 0x1F, [0x04] = 0x20, [0x05] = 0x21, [0x06] = 0x22,
    [0x07] = 0x23, [0x08] = 0x24, [0x09] = 0x25, [0x0A] = 0x26, [0x0B] = 0x27,
    [0x0C] = 0x2D, [0x0D] = 0x2E, [0x0E] = 0x2A, [0x0F] = 0x2B,
    [0x10] = 0x14, [0x11] = 0x1A, [0x12] = 0x08, [0x13] = 0x15, [0x14] = 0x17,
    [0x15] = 0x1C, [0x16] = 0x18, [0x17] = 0x0C, [0x18] = 0x12, [0x19] = 0x13,
    [0x1A] = 0x2F, [0x1B] = 0x30, [0x1C] = 0x28, [0x1D] = 0xE0,
    [0x1E] = 0x04, [0x1F] = 0x16, [0x20] = 0x07, [0x21] = 0x09, [0x22] = 0x0A,
    [0x23] = 0x0B, [0x24] = 0x0D, [0x25] = 0x0E, [0x26] = 0x0F, [0x27] = 0x33,
    [0x28] = 0x34, [0x29] = 0x35, [0x2A] = 0xE1, [0x2B] = 0x31,
    [0x2C] = 0x1D, [0x2D] = 0x1B, [0x2E] = 0x06, [0x2F] = 0x19, [0x30] = 0x05,
    [0x31] = 0x11, [0x32] = 0x10, [0x33] = 0x36, [0x34] = 0x37, [0x35] = 0x38,
    [0x36] = 0xE5, [0x37] = 0x55, [0x38] = 0xE2, [0x39] = 0x2C, [0x3A] = 0x39,
    [0x3B] = 0x3A, [0x3C] = 0x3B, [0x3D] = 0x3C, [0x3E] = 0x3D, [0x3F] = 0x3E,
    [0x40] = 0x3F, [0x41] = 0x40, [0x42] = 0x41, [0x43] = 0x42, [0x44] = 0x43,
    [0x45] = 0x53, [0x46] = 0x47,
    [0x47] = 0x5F, [0x48] = 0x60, [0x49] = 0x61, [0x4A] = 0x56,
    [0x4B] = 0x5C, [0x4C] = 0x5D, [0x4D] = 0x5E, [0x4E] = 0x57,
    [0x4F] = 0x59, [0x50] = 0x5A, [0x51] = 0x5B, [0x52] = 0x62, [0x53] = 0x63,
    [0x56] = 0x64, [0x57] = 0x44, [0x58] = 0x45,
};

/* The same after an 0xE0 prefix. */
static const uint8_t extended_usage[0x5E] = {
    [0x1C] = 0x58, /* Keypad Enter */
    [0x1D] = 0xE4, /* Right Ctrl */
    [0x35] = 0x54, /* Keypad / */
    [0x37] = 0x46, /* Print Screen */
    [0x38] = 0xE6, /* Right Alt */
    [0x46] = 0x48, /* Ctrl+Break, which is Pause */
    [0x47] = 0x4A, [0x48] = 0x52, [0x49] = 0x4B,
    [0x4B] = 0x50, [0x4D] = 0x4F,
    [0x4F] = 0x4D, [0x50] = 0x51, [0x51] = 0x4E,
    [0x52] = 0x49, [0x53] = 0x4C,
    [0x5B] = 0xE3, [0x5C] = 0xE7, [0x5D] = 0x65,
};
/* clang-format on */

void ps2_keyboard_init(Ps2Keyboard *keyboard)
{
    memset(keyboard, 0, sizeof(*keyboard));
}

static uint8_t lookup(const uint8_t *table, size_t len, uint8_t code)
{
    return code < len ? table[code] : 0;
}

static ps2_keyboard_result_t emit(Ps2Keyboard *keyboard, uint8_t usage, uint16_t scan, bool pressed,
                                  InputKeyEvent *out)
{
    if (usage >= HID_FIRST_MODIFIER && usage <= HID_LAST_MODIFIER) {
        uint8_t bit = (uint8_t) (1U << (usage - HID_FIRST_MODIFIER));

        if (pressed) {
            keyboard->modifiers |= bit;
        } else {
            keyboard->modifiers &= (uint8_t) ~bit;
        }
    }

    out->usage = usage;
    out->scan = scan;
    out->pressed = pressed ? 1 : 0;
    out->modifiers = keyboard->modifiers;

    return Ps2KeyboardKey;
}

static ps2_keyboard_result_t feed_idle(Ps2Keyboard *keyboard, uint8_t byte, InputKeyEvent *out)
{
    if (byte == PREFIX_EXTENDED) {
        keyboard->state = Ps2KeyboardAfterE0;
        return Ps2KeyboardNothing;
    }

    if (byte == PREFIX_PAUSE) {
        keyboard->state = Ps2KeyboardInE1;
        keyboard->e1_len = 0;
        return Ps2KeyboardNothing;
    }

    uint8_t code = byte & CODE_MASK;
    uint8_t usage = lookup(base_usage, sizeof(base_usage), code);

    if (usage == 0) {
        keyboard->unknown++;
        return Ps2KeyboardNothing;
    }

    return emit(keyboard, usage, code, (byte & BREAK_BIT) == 0, out);
}

static ps2_keyboard_result_t feed_extended(Ps2Keyboard *keyboard, uint8_t byte, InputKeyEvent *out)
{
    keyboard->state = Ps2KeyboardIdle;

    if (byte == PREFIX_EXTENDED || byte == PREFIX_PAUSE) {
        /* The prefix before it was cut short; this one starts afresh. */
        keyboard->resyncs++;
        return feed_idle(keyboard, byte, out);
    }

    uint8_t code = byte & CODE_MASK;

    if (code == FAKE_SHIFT_LEFT || code == FAKE_SHIFT_RIGHT) {
        return Ps2KeyboardNothing;
    }

    uint8_t usage = lookup(extended_usage, sizeof(extended_usage), code);

    if (usage == 0) {
        keyboard->unknown++;
        return Ps2KeyboardNothing;
    }

    return emit(keyboard, usage, (uint16_t) (SCAN_EXTENDED | code), (byte & BREAK_BIT) == 0, out);
}

static ps2_keyboard_result_t feed_pause(Ps2Keyboard *keyboard, uint8_t byte, InputKeyEvent *out)
{
    static const uint8_t make[2] = {PAUSE_MAKE_FIRST, PAUSE_MAKE_SECOND};
    static const uint8_t brk[2] = {PAUSE_BREAK_FIRST, PAUSE_BREAK_SECOND};
    uint8_t at = keyboard->e1_len;

    keyboard->e1_bytes[at] = byte;
    keyboard->e1_len++;

    bool is_make = memcmp(keyboard->e1_bytes, make, keyboard->e1_len) == 0;
    bool is_break = memcmp(keyboard->e1_bytes, brk, keyboard->e1_len) == 0;

    if (!is_make && !is_break) {
        keyboard->state = Ps2KeyboardIdle;
        keyboard->resyncs++;
        return feed_idle(keyboard, byte, out);
    }

    if (keyboard->e1_len < sizeof(keyboard->e1_bytes)) {
        return Ps2KeyboardNothing;
    }

    keyboard->state = Ps2KeyboardIdle;

    return emit(keyboard, HID_PAUSE, SCAN_PAUSE, is_make, out);
}

ps2_keyboard_result_t ps2_keyboard_feed(Ps2Keyboard *keyboard, uint8_t byte, InputKeyEvent *out)
{
    switch (keyboard->state) {
    case Ps2KeyboardAfterE0:
        return feed_extended(keyboard, byte, out);
    case Ps2KeyboardInE1:
        return feed_pause(keyboard, byte, out);
    case Ps2KeyboardIdle:
    default:
        return feed_idle(keyboard, byte, out);
    }
}
