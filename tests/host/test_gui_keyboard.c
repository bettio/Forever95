/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <string.h>

#include "gui_keyboard.h"

/* HID usages and set 1 codes of the keys the tests press. */
#define USAGE_A 0x04U
#define USAGE_X 0x1BU
#define USAGE_1 0x1EU
#define USAGE_ENTER 0x28U
#define USAGE_SEMICOLON 0x33U
#define USAGE_CAPS 0x39U
#define USAGE_F10 0x43U
#define USAGE_RIGHT 0x4FU
#define USAGE_NUM_LOCK 0x53U
#define USAGE_KEYPAD_ENTER 0x58U
#define USAGE_KEYPAD_1 0x59U
#define USAGE_LEFT_CONTROL 0xE0U
#define USAGE_LEFT_SHIFT 0xE1U
#define USAGE_LEFT_ALT 0xE2U
#define USAGE_RIGHT_CONTROL 0xE4U
#define USAGE_RIGHT_SHIFT 0xE5U

static InputKeyEvent key(uint16_t usage, uint16_t scan, bool pressed)
{
    InputKeyEvent event;

    memset(&event, 0, sizeof(event));
    event.usage = usage;
    event.scan = scan;
    event.pressed = pressed ? 1 : 0;

    return event;
}

static GuiKeyStroke stroke(GuiKeyboard *keyboard, uint16_t usage, uint16_t scan, bool pressed)
{
    InputKeyEvent event = key(usage, scan, pressed);
    GuiKeyStroke out;

    memset(&out, 0, sizeof(out));
    host_expect("the key makes a message", gui_keyboard_apply(keyboard, &event, &out));

    return out;
}

static void test_vk(void)
{
    host_expect_u32("a letter is its capital", gui_keyboard_vk(USAGE_A, false), 'A');
    host_expect_u32("a digit is itself", gui_keyboard_vk(USAGE_1, false), '1');
    host_expect_u32("';' is VK_OEM_1", gui_keyboard_vk(USAGE_SEMICOLON, false), VK_OEM_1);
    host_expect_u32("both Shifts are VK_SHIFT", gui_keyboard_vk(USAGE_RIGHT_SHIFT, false),
                    VK_SHIFT);
    host_expect_u32("right Ctrl is VK_CONTROL", gui_keyboard_vk(USAGE_RIGHT_CONTROL, false),
                    VK_CONTROL);
    host_expect_u32("keypad Enter is VK_RETURN", gui_keyboard_vk(USAGE_KEYPAD_ENTER, false),
                    VK_RETURN);
    host_expect_u32("keypad 1 is End with Num Lock off", gui_keyboard_vk(USAGE_KEYPAD_1, false),
                    VK_END);
    host_expect_u32("and VK_NUMPAD1 with it on", gui_keyboard_vk(USAGE_KEYPAD_1, true),
                    VK_NUMPAD0 + 1);
    host_expect_u32("F10", gui_keyboard_vk(USAGE_F10, false), VK_F10);
    host_expect_u32("an unknown usage is nothing", gui_keyboard_vk(0x32, false), 0);
    host_expect_u32("a usage is found for a virtual key", gui_keyboard_usage('X'), USAGE_X);
    host_expect_u32("VK_CONTROL finds left Ctrl", gui_keyboard_usage(VK_CONTROL),
                    USAGE_LEFT_CONTROL);
    host_expect_u32("no usage for VK_LSHIFT", gui_keyboard_usage(0xA0), 0);
}

/* Q13KEYS key_a and shift_a: the lParams Windows 95 built. */
static void test_plain_keys(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    out = stroke(&keyboard, USAGE_A, 0x1E, true);
    host_expect_u32("a press is WM_KEYDOWN", out.message, WM_KEYDOWN);
    host_expect_u32("for 'A'", out.vk, 'A');
    host_expect_u32("count 1, scan 1E", out.lparam, 0x001E0001U);
    out = stroke(&keyboard, USAGE_A, 0x1E, false);
    host_expect_u32("a release is WM_KEYUP", out.message, WM_KEYUP);
    host_expect_u32("previous and transition set", out.lparam, 0xC01E0001U);

    out = stroke(&keyboard, USAGE_LEFT_SHIFT, 0x2A, true);
    host_expect_u32("Shift is a key", out.vk, VK_SHIFT);
    host_expect_u32("Shift's lParam", out.lparam, 0x002A0001U);
    host_expect("Shift is held", (keyboard.state[VK_SHIFT] & GUI_KEY_DOWN) != 0);

    out = stroke(&keyboard, USAGE_RIGHT, 0xE04D, true);
    host_expect_u32("an extended key sets bit 24", out.lparam, 0x014D0001U);
    out = stroke(&keyboard, USAGE_RIGHT_CONTROL, 0xE01D, true);
    host_expect_u32("right Ctrl is extended", out.lparam, 0x011D0001U);
    host_expect("Ctrl is held", (keyboard.state[VK_CONTROL] & GUI_KEY_DOWN) != 0);
}

/* A key held down: each repeat says it was down before, and toggles nothing. */
static void test_repeat(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    out = stroke(&keyboard, USAGE_A, 0x1E, true);
    host_expect_u32("the first press toggles", keyboard.state['A'], GUI_KEY_DOWN | GUI_KEY_TOGGLED);
    out = stroke(&keyboard, USAGE_A, 0x1E, true);
    host_expect_u32("a repeat is still WM_KEYDOWN", out.message, WM_KEYDOWN);
    host_expect_u32("with the previous bit", out.lparam, 0x401E0001U);
    host_expect_u32("and no second toggle", keyboard.state['A'], GUI_KEY_DOWN | GUI_KEY_TOGGLED);
    out = stroke(&keyboard, USAGE_A, 0x1E, false);
    host_expect_u32("released, the toggle stays", keyboard.state['A'], GUI_KEY_TOGGLED);
}

/* Q13KEYS alt_x, alt and f10. */
static void test_system_keys(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, true);
    host_expect_u32("Alt is a system key", out.message, WM_SYSKEYDOWN);
    host_expect_u32("with the context bit", out.lparam, 0x20380001U);
    out = stroke(&keyboard, USAGE_X, 0x2D, true);
    host_expect_u32("a key with Alt is a system key", out.message, WM_SYSKEYDOWN);
    host_expect_u32("with the context bit too", out.lparam, 0x202D0001U);
    out = stroke(&keyboard, USAGE_X, 0x2D, false);
    host_expect_u32("and so is its release", out.message, WM_SYSKEYUP);
    host_expect_u32("still in context", out.lparam, 0xE02D0001U);
    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, false);
    host_expect_u32("Alt let go after a key is a plain release", out.message, WM_KEYUP);
    host_expect_u32("out of context", out.lparam, 0xC0380001U);

    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, true);
    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, false);
    host_expect_u32("Alt alone let go is a system key", out.message, WM_SYSKEYUP);
    host_expect_u32("out of context", out.lparam, 0xC0380001U);

    out = stroke(&keyboard, USAGE_F10, 0x44, true);
    host_expect_u32("F10 is a system key", out.message, WM_SYSKEYDOWN);
    host_expect_u32("without context", out.lparam, 0x00440001U);
    out = stroke(&keyboard, USAGE_F10, 0x44, false);
    host_expect_u32("so is its release", out.message, WM_SYSKEYUP);

    out = stroke(&keyboard, USAGE_LEFT_CONTROL, 0x1D, true);
    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, true);
    out = stroke(&keyboard, USAGE_X, 0x2D, true);
    host_expect_u32("Ctrl with Alt is not a system key", out.message, WM_KEYDOWN);
}

static void test_retrieve(void)
{
    uint8_t state[GUI_KEY_COUNT];

    memset(state, 0, sizeof(state));
    gui_keyboard_retrieve(state, WM_KEYDOWN, 'A', 0x001E0001U);
    host_expect_u32("a press retrieved holds and toggles", state['A'], 0x81);
    gui_keyboard_retrieve(state, WM_KEYDOWN, 'A', 0x401E0001U);
    host_expect_u32("a repeat does not toggle", state['A'], 0x81);
    gui_keyboard_retrieve(state, WM_KEYUP, 'A', 0xC01E0001U);
    host_expect_u32("a release lets go", state['A'], 0x01);
    gui_keyboard_retrieve(state, WM_SYSKEYDOWN, 'A', 0x201E0001U);
    host_expect_u32("a system key counts too", state['A'], 0x80);
    gui_keyboard_retrieve(state, WM_CHAR, 'B', 0);
    host_expect_u32("a character is not a key", state['B'], 0);
}

static uint32_t char_of(const uint8_t *state, uint32_t vk)
{
    uint32_t value = 0;

    return gui_keyboard_char(state, vk, &value) ? value : 0xFFFFFFFFU;
}

/* Q13KEYS's characters. */
static void test_chars(void)
{
    uint8_t state[GUI_KEY_COUNT];

    memset(state, 0, sizeof(state));
    host_expect_u32("'a'", char_of(state, 'A'), 'a');
    host_expect_u32("'1'", char_of(state, '1'), '1');
    host_expect_u32("';'", char_of(state, VK_OEM_1), ';');
    host_expect_u32("Enter", char_of(state, VK_RETURN), '\r');
    host_expect_u32("Backspace", char_of(state, VK_BACK), '\b');
    host_expect_u32("Tab", char_of(state, VK_TAB), '\t');
    host_expect_u32("Escape", char_of(state, VK_ESCAPE), 0x1B);
    host_expect_u32("Space", char_of(state, VK_SPACE), ' ');
    host_expect_u32("Shift makes nothing", char_of(state, VK_SHIFT), 0xFFFFFFFFU);
    host_expect_u32("F10 makes nothing", char_of(state, VK_F10), 0xFFFFFFFFU);
    host_expect_u32("an arrow makes nothing", char_of(state, VK_RIGHT), 0xFFFFFFFFU);

    state[VK_SHIFT] = GUI_KEY_DOWN;
    host_expect_u32("Shift+a", char_of(state, 'A'), 'A');
    host_expect_u32("Shift+1", char_of(state, '1'), '!');
    host_expect_u32("Shift+;", char_of(state, VK_OEM_1), ':');

    state[VK_CAPITAL] = GUI_KEY_TOGGLED;
    host_expect_u32("Caps with Shift is lower case", char_of(state, 'A'), 'a');
    host_expect_u32("Caps leaves digits alone", char_of(state, '1'), '!');
    state[VK_SHIFT] = 0;
    host_expect_u32("Caps alone is upper case", char_of(state, 'A'), 'A');
    state[VK_CAPITAL] = GUI_KEY_DOWN;
    host_expect_u32("Caps held but off does nothing", char_of(state, 'A'), 'a');

    state[VK_CAPITAL] = 0;
    state[VK_CONTROL] = GUI_KEY_DOWN;
    host_expect_u32("Ctrl+A is 1", char_of(state, 'A'), 1);
    host_expect_u32("Ctrl+1 is nothing", char_of(state, '1'), 0xFFFFFFFFU);

    state[VK_CONTROL] = 0;
    state[VK_MENU] = GUI_KEY_DOWN;
    host_expect_u32("Alt+x is 'x'", char_of(state, 'X'), 'x');
    host_expect_u32("keypad 1", char_of(state, VK_NUMPAD0 + 1), '1');
}

static void test_num_lock(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    out = stroke(&keyboard, USAGE_KEYPAD_1, 0x4F, true);
    host_expect_u32("keypad 1 starts as End", out.vk, VK_END);
    out = stroke(&keyboard, USAGE_KEYPAD_1, 0x4F, false);
    out = stroke(&keyboard, USAGE_NUM_LOCK, 0x45, true);
    out = stroke(&keyboard, USAGE_NUM_LOCK, 0x45, false);
    out = stroke(&keyboard, USAGE_KEYPAD_1, 0x4F, true);
    host_expect_u32("and is a digit after Num Lock", out.vk, VK_NUMPAD0 + 1);

    InputKeyEvent none = key(0x32, 0x2B, true);

    host_expect("a key with no virtual key makes nothing",
                !gui_keyboard_apply(&keyboard, &none, &out));
    out = stroke(&keyboard, USAGE_CAPS, 0x3A, true);
    host_expect_u32("Caps Lock toggles on its press", keyboard.state[VK_CAPITAL],
                    GUI_KEY_DOWN | GUI_KEY_TOGGLED);
    host_expect("keypad Enter reaches Enter's key",
                gui_keyboard_vk(USAGE_ENTER, false) == gui_keyboard_vk(USAGE_KEYPAD_ENTER, false));
}

void test_gui_keyboard(void)
{
    test_vk();
    test_plain_keys();
    test_repeat();
    test_system_keys();
    test_retrieve();
    test_chars();
    test_num_lock();
}
