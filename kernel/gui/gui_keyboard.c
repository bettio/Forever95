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

/*
 * The set 1 scan codes from 0x01 to 0x58 on a US layout, the keypad's as
 * they are with Num Lock off (Q43USER: 0x4B is VK_LEFT, 0x53 VK_DELETE).
 * That 0x45 is Num Lock is PROVISIONAL.
 */
/* clang-format off */
static const uint8_t scan_vk[0x59] = {
    [0x01] = VK_ESCAPE, '1', '2', '3', '4', '5', '6', '7', '8', '9', '0',
    VK_OEM_MINUS, VK_OEM_PLUS, VK_BACK, VK_TAB,
    [0x10] = 'Q', 'W', 'E', 'R', 'T', 'Y', 'U', 'I', 'O', 'P', VK_OEM_4, VK_OEM_6,
    VK_RETURN, VK_CONTROL,
    [0x1E] = 'A', 'S', 'D', 'F', 'G', 'H', 'J', 'K', 'L', VK_OEM_1, VK_OEM_7, VK_OEM_3,
    VK_SHIFT, VK_OEM_5,
    [0x2C] = 'Z', 'X', 'C', 'V', 'B', 'N', 'M', VK_OEM_COMMA, VK_OEM_PERIOD, VK_OEM_2,
    VK_SHIFT, VK_MULTIPLY, VK_MENU, VK_SPACE, VK_CAPITAL,
    [0x3B] = VK_F1, VK_F1 + 1, VK_F1 + 2, VK_F1 + 3, VK_F1 + 4, VK_F1 + 5, VK_F1 + 6,
    VK_F1 + 7, VK_F1 + 8, VK_F1 + 9,
    [0x45] = VK_NUMLOCK, VK_SCROLL, VK_HOME, VK_UP, VK_PRIOR, VK_SUBTRACT, VK_LEFT, VK_CLEAR,
    VK_RIGHT, VK_ADD, VK_END, VK_DOWN, VK_NEXT, VK_INSERT, VK_DELETE,
    [0x57] = VK_F1 + 10, VK_F1 + 11,
};

/* The keypad's scan codes for VK_NUMPAD0 to VK_NUMPAD9. */
static const uint8_t keypad_scan[10] = {
    0x52, 0x4F, 0x50, 0x51, 0x4B, 0x4C, 0x4D, 0x47, 0x48, 0x49,
};
/* clang-format on */

#define SCAN_LEFT_SHIFT 0x2AU
#define SCAN_RIGHT_SHIFT 0x36U
#define SCAN_KEYPAD_PERIOD 0x53U

typedef struct GuiKeyName
{
    uint8_t scan;
    const char *name;
} GuiKeyName;

/*
 * The names Windows 95 gives the keys of a US keyboard, by scan code, plain
 * and extended; a key not named here is named by its character. Q62SVC read
 * them all back through GetKeyNameTextA: 56h's alone is another there, a
 * backslash.
 */
/* clang-format off */
static const GuiKeyName plain_names[] = {
    {0x01, "Esc"},
    {0x0E, "Backspace"},
    {0x0F, "Tab"},
    {0x1C, "Enter"},
    {0x1D, "Ctrl"},
    {0x2A, "Shift"},
    {0x36, "Right Shift"},
    {0x37, "Num *"},
    {0x38, "Alt"},
    {0x39, "Space"},
    {0x3A, "Caps Lock"},
    {0x3B, "F1"},
    {0x3C, "F2"},
    {0x3D, "F3"},
    {0x3E, "F4"},
    {0x3F, "F5"},
    {0x40, "F6"},
    {0x41, "F7"},
    {0x42, "F8"},
    {0x43, "F9"},
    {0x44, "F10"},
    {0x45, "Pause"},
    {0x46, "Scroll Lock"},
    {0x47, "Num 7"},
    {0x48, "Num 8"},
    {0x49, "Num 9"},
    {0x4A, "Num -"},
    {0x4B, "Num 4"},
    {0x4C, "Num 5"},
    {0x4D, "Num 6"},
    {0x4E, "Num +"},
    {0x4F, "Num 1"},
    {0x50, "Num 2"},
    {0x51, "Num 3"},
    {0x52, "Num 0"},
    {0x53, "Num Del"},
    {0x56, "Help"},
    {0x57, "F11"},
    {0x58, "F12"},
};

static const GuiKeyName extended_names[] = {
    {0x01, "Print Screen"},
    {0x1C, "Num Enter"},
    {0x1D, "Right Ctrl"},
    {0x35, "Num /"},
    {0x38, "Right Alt"},
    {0x45, "Num Lock"},
    {0x47, "Home"},
    {0x48, "Up"},
    {0x49, "Page Up"},
    {0x4B, "Left"},
    {0x4D, "Right"},
    {0x4F, "End"},
    {0x50, "Down"},
    {0x51, "Page Down"},
    {0x52, "Ins"},
    {0x53, "Del"},
    {0x5B, "Left Windows"},
    {0x5C, "Right Windows"},
    {0x5D, "Application"},
};
/* clang-format on */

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

static uint8_t key_bit(uint32_t vk)
{
    return (uint8_t) (1U << (vk % 8U));
}

/* Every press counts, a repeat's too (PROVISIONAL). */
static void note_press(GuiKeyboard *keyboard, uint32_t vk)
{
    keyboard->pressed[vk / 8U] |= key_bit(vk);
}

void gui_keyboard_take(GuiKeyboard *keyboard, uint32_t vk)
{
    keyboard->taken[vk / 8U] |= key_bit(vk);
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
    bool taken = (keyboard->taken[vk / 8U] & key_bit(vk)) != 0;

    keyboard->taken[vk / 8U] &= (uint8_t) ~key_bit(vk);
    if (down) {
        if (!was_down) {
            state[vk] ^= GUI_KEY_TOGGLED;
        }
        state[vk] |= GUI_KEY_DOWN;
        note_press(keyboard, vk);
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
    if ((was_down || !down) && !taken) {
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

bool gui_keyboard_to_ascii(const uint8_t *state, uint32_t vk, uint32_t scan, uint32_t *char_out)
{
    bool shift = held(state, VK_SHIFT);
    bool control = held(state, VK_CONTROL);
    bool alt = held(state, VK_MENU);
    bool letter = vk >= 'A' && vk <= 'Z';

    if ((scan & GUI_SCAN_RELEASED) != 0) {
        return false;
    }
    if (shift && control && !alt && !letter) {
        /* Ctrl+^ and Ctrl+_, which Shift takes part in. */
        if (vk != '6' && vk != VK_OEM_MINUS) {
            return false;
        }
        *char_out = vk == '6' ? 0x1EU : 0x1FU;
        return true;
    }
    if (shift || control || alt) {
        if (vk == VK_ESCAPE || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9U)) {
            return false;
        }
    } else if (vk == VK_CANCEL) {
        *char_out = 0x03U;
        return true;
    }

    /* The key a keyboard of 102 keys has beside the left Shift is another backslash. */
    return gui_keyboard_char(state, vk == VK_OEM_102 ? VK_OEM_5 : vk, char_out);
}

static bool numpad_key(uint32_t vk)
{
    return vk >= VK_NUMPAD0 && vk <= VK_DIVIDE;
}

uint32_t gui_keyboard_scan(uint8_t character)
{
    if (character >= 'a' && character <= 'z') {
        return character - 'a' + 'A';
    }
    if (character >= 'A' && character <= 'Z') {
        return GUI_KEY_TYPED_SHIFT | character;
    }
    if (character >= '0' && character <= '9') {
        return character;
    }
    for (uint32_t digit = 0; digit < 10U; digit++) {
        if ((uint8_t) digits_shifted[digit] == character) {
            return GUI_KEY_TYPED_SHIFT | ('0' + digit);
        }
    }

    static const uint32_t columns[3] = {0, GUI_KEY_TYPED_SHIFT, GUI_KEY_TYPED_CONTROL};

    for (uint32_t column = 0; column < 3U; column++) {
        for (size_t index = 0; index < sizeof(other_keys) / sizeof(other_keys[0]); index++) {
            const GuiKeyChars *key = &other_keys[index];
            uint8_t typed = column == 0 ? key->plain : column == 1 ? key->shifted : key->control;

            if (!numpad_key(key->vk) && typed != 0 && typed == character) {
                return columns[column] | key->vk;
            }
        }
    }
    if (character >= 1 && character <= 26) {
        return GUI_KEY_TYPED_CONTROL | (character - 1U + 'A');
    }
    for (size_t index = 0; index < sizeof(other_keys) / sizeof(other_keys[0]); index++) {
        if (numpad_key(other_keys[index].vk) && other_keys[index].plain == character) {
            return other_keys[index].vk;
        }
    }

    return GUI_KEY_TYPED_NONE;
}

void gui_keyboard_button(GuiKeyboard *keyboard, uint32_t vk, bool down)
{
    if (vk >= GUI_KEY_COUNT) {
        return;
    }

    if (down) {
        if (!held(keyboard->state, vk)) {
            note_press(keyboard, vk);
        }
        keyboard->state[vk] |= GUI_KEY_DOWN;
    } else {
        keyboard->state[vk] &= (uint8_t) ~GUI_KEY_DOWN;
    }
}

uint32_t gui_keyboard_async(GuiKeyboard *keyboard, uint32_t vk)
{
    if (vk >= GUI_KEY_COUNT) {
        return 0;
    }

    uint8_t bit = (uint8_t) (1U << (vk % 8U));
    uint32_t answer = held(keyboard->state, vk) ? 0x8000U : 0;

    if ((keyboard->pressed[vk / 8U] & bit) != 0) {
        answer |= 1U;
        keyboard->pressed[vk / 8U] &= (uint8_t) ~bit;
    }

    return answer;
}

/* The character a key makes on its own: a letter's capital, and nothing for the keypad's digits. */
static uint32_t plain_char(uint32_t vk)
{
    if ((vk >= 'A' && vk <= 'Z') || (vk >= '0' && vk <= '9')) {
        return vk;
    }
    /* The keypad's '.' goes with its digits, which Num Lock decides (PROVISIONAL). */
    if (vk == VK_DECIMAL) {
        return 0;
    }

    for (size_t index = 0; index < sizeof(other_keys) / sizeof(other_keys[0]); index++) {
        if (other_keys[index].vk == vk) {
            return other_keys[index].plain;
        }
    }

    return 0;
}

static uint32_t vk_scan(uint32_t vk)
{
    if (vk == 0) {
        return 0;
    }
    if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD0 + 9U) {
        return keypad_scan[vk - VK_NUMPAD0];
    }
    if (vk == VK_DECIMAL) {
        return SCAN_KEYPAD_PERIOD;
    }

    for (uint32_t scan = 1; scan < sizeof(scan_vk); scan++) {
        if (scan_vk[scan] == vk) {
            return scan;
        }
    }

    return 0;
}

uint32_t gui_keyboard_map(uint32_t code, uint32_t mode)
{
    switch (mode) {
    case GUI_KEYBOARD_VK_TO_SCAN:
        return vk_scan(code);
    case GUI_KEYBOARD_SCAN_TO_VK:
        return code < sizeof(scan_vk) ? scan_vk[code] : 0;
    case GUI_KEYBOARD_VK_TO_CHAR:
        return plain_char(code);
    default:
        return 0;
    }
}

static const char *find_name(const GuiKeyName *names, size_t count, uint32_t scan)
{
    for (size_t index = 0; index < count; index++) {
        if (names[index].scan == scan) {
            return names[index].name;
        }
    }

    return NULL;
}

uint32_t gui_keyboard_key_name(uint32_t lparam, char *out, uint32_t size)
{
    uint32_t scan = (lparam >> GUI_KEY_SCAN_SHIFT) & 0xFFU;
    bool extended = (lparam & GUI_KEY_EXTENDED) != 0;
    char character[2] = {0, 0};
    const char *name;

    /* Not telling left from right names Right Shift as Shift (Q43USER, rshiftdc). */
    if ((lparam & GUI_KEY_DONT_CARE) != 0 && !extended && scan == SCAN_RIGHT_SHIFT) {
        scan = SCAN_LEFT_SHIFT;
    }

    if (extended) {
        name = find_name(extended_names, sizeof(extended_names) / sizeof(extended_names[0]), scan);
    } else {
        name = find_name(plain_names, sizeof(plain_names) / sizeof(plain_names[0]), scan);
        if (name == NULL) {
            character[0] = (char) plain_char(gui_keyboard_map(scan, GUI_KEYBOARD_SCAN_TO_VK));
            name = character[0] > ' ' ? character : NULL;
        }
    }

    uint32_t length = name != NULL ? (uint32_t) strlen(name) : 0;
    uint32_t written = length < size ? length : size;

    if (written != 0) {
        memcpy(out, name, written);
    }
    if (written < size) {
        out[written] = '\0';
    }

    return written;
}
