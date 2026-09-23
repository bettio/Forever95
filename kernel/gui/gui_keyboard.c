/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "gui_keyboard.h"

#include <stddef.h>

#include "libk.h"

/* Keyboard/Keypad page usages the mapping names. */
#define USAGE_KEYPAD_1 0x59U
#define USAGE_KEYPAD_PERIOD 0x63U
#define USAGE_LEFT_CONTROL 0xE0U
#define USAGE_RIGHT_GUI 0xE7U

/* Set 1 Pause, which the decoder reports with its E1 prefix. */
#define SCAN_PAUSE_PREFIXED 0xE11DU
#define SCAN_PAUSE 0x45U

/* The keys from 0x04 to 0x65 on a US layout; 0 for none. */
/* clang-format off */
static const uint8_t base_vk[0x66] = {
    [0x04] = 'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M',
    'N', 'O', 'P', 'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z',
    [0x1E] = '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    [0x28] = VK_RETURN, VK_ESCAPE, VK_BACK, VK_TAB, VK_SPACE,
    [0x2D] = VK_OEM_MINUS, VK_OEM_PLUS, VK_OEM_4, VK_OEM_6, VK_OEM_5,
    [0x33] = VK_OEM_1, VK_OEM_7, VK_OEM_3, VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_2,
    [0x39] = VK_CAPITAL,
    [0x3A] = VK_F1, VK_F1 + 1, VK_F1 + 2, VK_F1 + 3, VK_F1 + 4, VK_F1 + 5,
    VK_F1 + 6, VK_F1 + 7, VK_F1 + 8, VK_F1 + 9, VK_F1 + 10, VK_F1 + 11,
    [0x46] = VK_SNAPSHOT, VK_SCROLL, VK_PAUSE,
    [0x49] = VK_INSERT, VK_HOME, VK_PRIOR, VK_DELETE, VK_END, VK_NEXT,
    [0x4F] = VK_RIGHT, VK_LEFT, VK_DOWN, VK_UP,
    [0x53] = VK_NUMLOCK, VK_DIVIDE, VK_MULTIPLY, VK_SUBTRACT, VK_ADD, VK_RETURN,
    [0x65] = VK_APPS,
};

/* Keypad 1 to 9, 0 and '.', with Num Lock off and on. */
static const uint8_t keypad_cursor[11] = {
    VK_END, VK_DOWN, VK_NEXT, VK_LEFT, VK_CLEAR, VK_RIGHT, VK_HOME, VK_UP, VK_PRIOR,
    VK_INSERT, VK_DELETE,
};
static const uint8_t keypad_digit[11] = {
    VK_NUMPAD0 + 1, VK_NUMPAD0 + 2, VK_NUMPAD0 + 3, VK_NUMPAD0 + 4, VK_NUMPAD0 + 5,
    VK_NUMPAD0 + 6, VK_NUMPAD0 + 7, VK_NUMPAD0 + 8, VK_NUMPAD0 + 9, VK_NUMPAD0, VK_DECIMAL,
};

/* Left and right Ctrl, Shift, Alt and the Windows keys. */
static const uint8_t modifier_vk[8] = {
    VK_CONTROL, VK_SHIFT, VK_MENU, VK_LWIN, VK_CONTROL, VK_SHIFT, VK_MENU, VK_RWIN,
};
/* clang-format on */

/*
 * The keys whose character is not a letter's or a digit's: what they make
 * plain, with Shift, and with Ctrl, 0 for nothing. Measured: the digit row,
 * ';', Enter, Backspace, Tab, Escape and Space plain and shifted, Ctrl with
 * a digit (Q13KEYS). The rest of Ctrl's column is the US layout's
 * (PROVISIONAL).
 */
typedef struct GuiKeyChars
{
    uint8_t vk;
    uint8_t plain;
    uint8_t shifted;
    uint8_t control;
} GuiKeyChars;

/* One key per line, which clang-format would pack into columns. */
/* clang-format off */
static const GuiKeyChars other_keys[] = {
    {VK_SPACE, ' ', ' ', ' '},
    {VK_RETURN, '\r', '\r', '\n'},
    {VK_BACK, '\b', '\b', 0x7F},
    {VK_TAB, '\t', '\t', 0},
    {VK_ESCAPE, 0x1B, 0x1B, 0x1B},
    {VK_OEM_1, ';', ':', 0},
    {VK_OEM_PLUS, '=', '+', 0},
    {VK_OEM_COMMA, ',', '<', 0},
    {VK_OEM_MINUS, '-', '_', 0},
    {VK_OEM_PERIOD, '.', '>', 0},
    {VK_OEM_2, '/', '?', 0},
    {VK_OEM_3, '`', '~', 0},
    {VK_OEM_4, '[', '{', 0x1B},
    {VK_OEM_5, '\\', '|', 0x1C},
    {VK_OEM_6, ']', '}', 0x1D},
    {VK_OEM_7, '\'', '"', 0},
    {VK_MULTIPLY, '*', '*', 0},
    {VK_ADD, '+', '+', 0},
    {VK_SUBTRACT, '-', '-', 0},
    {VK_DECIMAL, '.', '.', 0},
    {VK_DIVIDE, '/', '/', 0},
};
/* clang-format on */

static const char digits_shifted[] = ")!@#$%^&*(";

void gui_keyboard_init(GuiKeyboard *keyboard)
{
    memset(keyboard, 0, sizeof(*keyboard));
}

uint32_t gui_keyboard_vk(uint16_t usage, bool num_lock)
{
    if (usage >= USAGE_KEYPAD_1 && usage <= USAGE_KEYPAD_PERIOD) {
        uint32_t index = usage - USAGE_KEYPAD_1;

        return num_lock ? keypad_digit[index] : keypad_cursor[index];
    }
    if (usage >= USAGE_LEFT_CONTROL && usage <= USAGE_RIGHT_GUI) {
        return modifier_vk[usage - USAGE_LEFT_CONTROL];
    }
    if (usage < sizeof(base_vk)) {
        return base_vk[usage];
    }

    return 0;
}

uint16_t gui_keyboard_usage(uint32_t vk)
{
    if (vk == 0) {
        return 0;
    }

    for (uint16_t usage = 0; usage <= USAGE_RIGHT_GUI; usage++) {
        if (gui_keyboard_vk(usage, true) == vk) {
            return usage;
        }
    }

    return 0;
}

static bool held(const uint8_t *state, uint32_t vk)
{
    return (state[vk] & GUI_KEY_DOWN) != 0;
}

/* The scan code and extended bit the lParam carries, from the set 1 code the event keeps. */
static uint32_t scan_bits(uint16_t scan)
{
    if (scan == SCAN_PAUSE_PREFIXED) {
        return SCAN_PAUSE << GUI_KEY_SCAN_SHIFT;
    }

    uint32_t bits = (uint32_t) (scan & 0xFFU) << GUI_KEY_SCAN_SHIFT;

    return (scan >> 8) == 0xE0U ? bits | GUI_KEY_EXTENDED : bits;
}

bool gui_keyboard_apply(GuiKeyboard *keyboard, const InputKeyEvent *event, GuiKeyStroke *out)
{
    uint8_t *state = keyboard->state;
    uint32_t vk = gui_keyboard_vk(event->usage, (state[VK_NUMLOCK] & GUI_KEY_TOGGLED) != 0);
    bool down = event->pressed != 0;

    if (vk == 0) {
        return false;
    }

    bool was_down = held(state, vk);

    if (down) {
        if (!was_down) {
            state[vk] ^= GUI_KEY_TOGGLED;
        }
        state[vk] |= GUI_KEY_DOWN;
    } else {
        state[vk] &= (uint8_t) ~GUI_KEY_DOWN;
    }

    bool alt = held(state, VK_MENU);
    bool control = held(state, VK_CONTROL);
    bool system;

    if (vk == VK_F10) {
        system = true;
    } else if (vk == VK_MENU && !down) {
        system = keyboard->alt_alone && !control;
    } else {
        system = alt && !control;
    }

    if (vk == VK_MENU) {
        keyboard->alt_alone = down && (!was_down || keyboard->alt_alone);
    } else if (down) {
        keyboard->alt_alone = false;
    }

    out->vk = vk;
    out->lparam = 1U | scan_bits(event->scan);
    if (alt) {
        out->lparam |= GUI_KEY_CONTEXT;
    }
    if (was_down || !down) {
        out->lparam |= GUI_KEY_PREVIOUS;
    }
    if (!down) {
        out->lparam |= GUI_KEY_TRANSITION;
    }
    if (system) {
        out->message = down ? WM_SYSKEYDOWN : WM_SYSKEYUP;
    } else {
        out->message = down ? WM_KEYDOWN : WM_KEYUP;
    }

    return true;
}

bool gui_keyboard_is_key_message(uint32_t message)
{
    return message == WM_KEYDOWN || message == WM_KEYUP || message == WM_SYSKEYDOWN ||
           message == WM_SYSKEYUP;
}

void gui_keyboard_retrieve(uint8_t *state, uint32_t message, uint32_t vk, uint32_t lparam)
{
    if (!gui_keyboard_is_key_message(message) || vk >= GUI_KEY_COUNT) {
        return;
    }

    if (message == WM_KEYDOWN || message == WM_SYSKEYDOWN) {
        if ((lparam & GUI_KEY_PREVIOUS) == 0) {
            state[vk] ^= GUI_KEY_TOGGLED;
        }
        state[vk] |= GUI_KEY_DOWN;
    } else {
        state[vk] &= (uint8_t) ~GUI_KEY_DOWN;
    }
}

bool gui_keyboard_char(const uint8_t *state, uint32_t vk, uint32_t *char_out)
{
    bool shift = held(state, VK_SHIFT);
    bool control = held(state, VK_CONTROL);
    bool caps = (state[VK_CAPITAL] & GUI_KEY_TOGGLED) != 0;
    uint32_t value = 0;

    /* Ctrl with Alt is AltGr, which a US layout gives nothing (PROVISIONAL). */
    if (control && held(state, VK_MENU)) {
        return false;
    }

    if (vk >= 'A' && vk <= 'Z') {
        if (control) {
            value = vk - 'A' + 1U;
        } else {
            value = shift != caps ? vk : vk - 'A' + 'a';
        }
    } else if (vk >= '0' && vk <= '9') {
        if (!control) {
            value = shift ? (uint8_t) digits_shifted[vk - '0'] : vk;
        }
    } else if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9U) {
        if (!control) {
            value = vk - VK_NUMPAD0 + '0';
        }
    } else {
        for (size_t index = 0; index < sizeof(other_keys) / sizeof(other_keys[0]); index++) {
            const GuiKeyChars *key = &other_keys[index];

            if (key->vk == vk) {
                value = control ? key->control : shift ? key->shifted : key->plain;
                break;
            }
        }
    }

    if (value == 0) {
        return false;
    }

    *char_out = value;

    return true;
}
