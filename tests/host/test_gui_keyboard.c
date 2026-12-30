/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "host_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui_keyboard.h"

#define STRINGIFY_VALUE(x) #x
#define STRINGIFY(x) STRINGIFY_VALUE(x)
#define TRACE_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q43USER.TXT"
#define ASCII_PATH STRINGIFY(FOREVER95_W95T_RESULTS) "/Q119USR.TXT"

/* HID usages and set 1 codes of the keys the tests press. */
#define USAGE_A 0x04U
#define USAGE_X 0x1BU
#define USAGE_1 0x1EU
#define USAGE_ENTER 0x28U
#define USAGE_SEMICOLON 0x33U
#define USAGE_CAPS 0x39U
#define USAGE_F10 0x43U
#define USAGE_F11 0x44U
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

/* Q113HOTM hot and held: a press nobody was told of is not behind the release. */
static void test_taken(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    out = stroke(&keyboard, USAGE_F11, 0x57, true);
    gui_keyboard_take(&keyboard, out.vk);
    host_expect("a key taken is down", (keyboard.state[out.vk] & GUI_KEY_DOWN) != 0);
    out = stroke(&keyboard, USAGE_F11, 0x57, true);
    host_expect_u32("a repeat is the first a window sees", out.lparam, 0x00570001U);
    gui_keyboard_take(&keyboard, out.vk);
    (void) stroke(&keyboard, USAGE_A, 0x1E, true);
    out = stroke(&keyboard, USAGE_A, 0x1E, false);
    host_expect_u32("another key was not taken", out.lparam, 0xC01E0001U);
    out = stroke(&keyboard, USAGE_F11, 0x57, false);
    host_expect_u32("its release says it was up", out.lparam, 0x80570001U);
    (void) stroke(&keyboard, USAGE_F11, 0x57, true);
    out = stroke(&keyboard, USAGE_F11, 0x57, false);
    host_expect_u32("the next one does not", out.lparam, 0xC0570001U);

    (void) stroke(&keyboard, USAGE_LEFT_ALT, 0x38, true);
    out = stroke(&keyboard, USAGE_X, 0x2D, true);
    gui_keyboard_take(&keyboard, out.vk);
    out = stroke(&keyboard, USAGE_X, 0x2D, false);
    host_expect_u32("Alt's context stays", out.lparam, 0xA02D0001U);
    out = stroke(&keyboard, USAGE_LEFT_ALT, 0x38, false);
    host_expect_u32("and Alt was not alone", out.message, WM_KEYUP);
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

static void test_async(void)
{
    GuiKeyboard keyboard;
    GuiKeyStroke out;

    gui_keyboard_init(&keyboard);
    host_expect_u32("a key never pressed is up and not pressed",
                    gui_keyboard_async(&keyboard, VK_SHIFT), 0);
    out = stroke(&keyboard, USAGE_LEFT_SHIFT, 0x2A, true);
    host_expect_u32("held and pressed since", gui_keyboard_async(&keyboard, VK_SHIFT), 0x8001);
    host_expect_u32("asking again forgets the press", gui_keyboard_async(&keyboard, VK_SHIFT),
                    0x8000);
    out = stroke(&keyboard, USAGE_LEFT_SHIFT, 0x2A, false);
    host_expect_u32("let go, nothing", gui_keyboard_async(&keyboard, VK_SHIFT), 0);
    out = stroke(&keyboard, USAGE_A, 0x1E, true);
    out = stroke(&keyboard, USAGE_A, 0x1E, false);
    host_expect_u32("a press already let go still answers its low bit",
                    gui_keyboard_async(&keyboard, 'A'), 1);
    host_expect_u32("once", gui_keyboard_async(&keyboard, 'A'), 0);
    host_expect("the keys are apart: Shift was not pressed again",
                gui_keyboard_async(&keyboard, VK_SHIFT) == 0);

    gui_keyboard_button(&keyboard, VK_LBUTTON, true);
    gui_keyboard_button(&keyboard, VK_LBUTTON, true);
    host_expect_u32("a button is a key", gui_keyboard_async(&keyboard, VK_LBUTTON), 0x8001);
    host_expect_u32("held, a button counts its press once",
                    gui_keyboard_async(&keyboard, VK_LBUTTON), 0x8000);
    gui_keyboard_button(&keyboard, VK_LBUTTON, false);
    host_expect_u32("and is let go", gui_keyboard_async(&keyboard, VK_LBUTTON), 0);
    host_expect("a button does not toggle the state the router reads",
                keyboard.state[VK_LBUTTON] == 0);
    host_expect_u32("past the keys, nothing", gui_keyboard_async(&keyboard, GUI_KEY_COUNT), 0);
    (void) out;
}

/* Q43USER's key table: each line's name, scan code, extended bit and "don't care" bit. */
typedef struct TraceKey
{
    const char *name;
    uint32_t scan;
    uint32_t extended;
    uint32_t dont_care;
} TraceKey;

/* clang-format off */
static const TraceKey trace_keys[] = {
    {"a", 0x1E, 0, 0}, {"one", 0x02, 0, 0}, {"f1", 0x3B, 0, 0}, {"enter", 0x1C, 0, 0},
    {"esc", 0x01, 0, 0}, {"space", 0x39, 0, 0}, {"tab", 0x0F, 0, 0}, {"back", 0x0E, 0, 0},
    {"lshift", 0x2A, 0, 0}, {"rshift", 0x36, 0, 0}, {"ctrl", 0x1D, 0, 0},
    {"rctrl", 0x1D, 1, 0}, {"alt", 0x38, 0, 0}, {"ralt", 0x38, 1, 0}, {"left", 0x4B, 1, 0},
    {"num4", 0x4B, 0, 0}, {"ins", 0x52, 1, 0}, {"del", 0x53, 1, 0}, {"home", 0x47, 1, 0},
    {"numlock", 0x45, 0, 0}, {"numdiv", 0x35, 1, 0}, {"numenter", 0x1C, 1, 0},
    {"rshiftdc", 0x36, 0, 1}, {"caps", 0x3A, 0, 0}, {"minus", 0x0C, 0, 0},
    {"none", 0x7F, 0, 0},
};
/* clang-format on */

static const TraceKey *trace_key(const char *name)
{
    for (size_t index = 0; index < sizeof(trace_keys) / sizeof(trace_keys[0]); index++) {
        if (strcmp(trace_keys[index].name, name) == 0) {
            return &trace_keys[index];
        }
    }

    return NULL;
}

static uint32_t trace_lparam(const TraceKey *key)
{
    return (key->scan << GUI_KEY_SCAN_SHIFT) | (key->extended << 24) | (key->dont_care << 25);
}

/* What one "kn" line says, replayed. */
static void replay_name(const char *line, uint32_t *replayed)
{
    char name[32];
    char text[32];
    int answer;

    if (sscanf(line, "Q43USER|kn|f=%31[^|]|r=%d|t=%31[^\r\n]", name, &answer, text) != 3) {
        return;
    }

    const TraceKey *key = trace_key(name);
    char got[GUI_KEY_NAME_SIZE];
    char label[96];

    host_expect("each traced key is in the table", key != NULL);
    if (key == NULL) {
        return;
    }

    memset(got, 0x55, sizeof(got));
    uint32_t written = gui_keyboard_key_name(trace_lparam(key), got, sizeof(got));

    snprintf(label, sizeof(label), "%s's name is %s", name, text);
    host_expect_u32(label, written, (uint32_t) answer);
    host_expect_string(label, written == 0 ? "-" : got, text);
    (*replayed)++;
}

static void replay_map(const char *line, uint32_t *replayed)
{
    unsigned code;
    unsigned first;
    unsigned second;
    char label[96];

    if (sscanf(line, "Q43USER|vk|vk=0x%x|m0=0x%x|m2=0x%x", &code, &first, &second) == 3) {
        snprintf(label, sizeof(label), "virtual key 0x%02X's scan code", code);
        host_expect_u32(label, gui_keyboard_map(code, GUI_KEYBOARD_VK_TO_SCAN), first);
        snprintf(label, sizeof(label), "virtual key 0x%02X's character", code);
        host_expect_u32(label, gui_keyboard_map(code, GUI_KEYBOARD_VK_TO_CHAR), second);
        (*replayed)++;
    } else if (sscanf(line, "Q43USER|sc|scan=0x%x|m1=0x%x|m3=0x%x", &code, &first, &second) == 3) {
        snprintf(label, sizeof(label), "scan code 0x%02X's virtual key", code);
        host_expect_u32(label, gui_keyboard_map(code, GUI_KEYBOARD_SCAN_TO_VK), first);
        snprintf(label, sizeof(label), "scan code 0x%02X in the fourth way", code);
        host_expect_u32(label, gui_keyboard_map(code, 3), second);
        (*replayed)++;
    }
}

static void replay_layout(const char *line, uint32_t *replayed)
{
    unsigned layout;
    char name[16];
    int type;
    int subtype;
    int keys;

    if (sscanf(line, "Q43USER|layout|hkl=0x%x|name=%15[^|]|type=%d|sub=%d|fkeys=%d", &layout, name,
               &type, &subtype, &keys) != 5) {
        return;
    }

    host_expect_u32("the layout", GUI_KEYBOARD_LAYOUT, layout);
    host_expect_string("its name", GUI_KEYBOARD_LAYOUT_NAME, name);
    host_expect_u32("the keyboard's type", GUI_KEYBOARD_TYPE, (uint32_t) type);
    host_expect_u32("its subtype", GUI_KEYBOARD_SUBTYPE, (uint32_t) subtype);
    host_expect_u32("its function keys", GUI_KEYBOARD_FUNCTION_KEYS, (uint32_t) keys);
    (*replayed)++;
}

/* Q43USER's key names, codes and layout, line by line. */
static void test_from_trace(void)
{
    FILE *file = fopen(TRACE_PATH, "rb");
    char line[256];
    uint32_t names = 0;
    uint32_t maps = 0;
    uint32_t layouts = 0;

    host_expect("Q43USER's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }

    while (fgets(line, sizeof(line), file) != NULL) {
        replay_name(line, &names);
        replay_map(line, &maps);
        replay_layout(line, &layouts);
        if (strncmp(line, "Q43USER|ans|f=kn_short|r=", 25) == 0) {
            char tiny[3] = {'x', 'x', 'x'};
            uint32_t written = gui_keyboard_key_name(0x1EU << GUI_KEY_SCAN_SHIFT, tiny, 1);

            host_expect_u32("a size of 1 takes one character", written,
                            (uint32_t) strtoul(line + 25, NULL, 10));
            host_expect("and no terminator past it", tiny[0] == 'A' && tiny[1] == 'x');
        }
    }
    fclose(file);

    host_expect_u32("every traced name was replayed", names, 26);
    host_expect_u32("every traced code was replayed", maps, 19);
    host_expect_u32("the layout line was replayed", layouts, 1);
}

static void test_names(void)
{
    char name[GUI_KEY_NAME_SIZE];

    host_expect_u32(
        "the longest name fits",
        gui_keyboard_key_name((0x5CU << GUI_KEY_SCAN_SHIFT) | GUI_KEY_EXTENDED, name, sizeof(name)),
        13);
    host_expect_string("as Windows 95 names it", name, "Right Windows");
    host_expect_u32("a key named by its character: ';'",
                    gui_keyboard_key_name(0x27U << GUI_KEY_SCAN_SHIFT, name, sizeof(name)), 1);
    host_expect_string("is ';'", name, ";");
    host_expect_u32(
        "an extended key with no name has none",
        gui_keyboard_key_name((0x1EU << GUI_KEY_SCAN_SHIFT) | GUI_KEY_EXTENDED, name, sizeof(name)),
        0);
    host_expect_string("and its buffer is emptied", name, "");
    host_expect_u32("a size of 0 writes nothing",
                    gui_keyboard_key_name(0x01U << GUI_KEY_SCAN_SHIFT, name, 0), 0);
    host_expect_u32(
        "Num Lock is the extended 0x45",
        gui_keyboard_key_name((0x45U << GUI_KEY_SCAN_SHIFT) | GUI_KEY_EXTENDED, name, sizeof(name)),
        8);
    host_expect_u32("the keypad's '.' has no character",
                    gui_keyboard_map(VK_DECIMAL, GUI_KEYBOARD_VK_TO_CHAR), 0);
    host_expect_u32("but a scan code", gui_keyboard_map(VK_DECIMAL, GUI_KEYBOARD_VK_TO_SCAN), 0x53);
    host_expect_u32("no virtual key has no scan code", gui_keyboard_map(0, 0), 0);
    host_expect_u32("past the table, no virtual key", gui_keyboard_map(0x59, 1), 0);
    host_expect_u32("a fifth way answers nothing", gui_keyboard_map('A', 4), 0);
}

/* VkKeyScanA's inverse of the table: the main keys first, plain, Shift, then Ctrl. */
static void test_scan(void)
{
    host_expect_u32("a", gui_keyboard_scan('a'), 'A');
    host_expect_u32("A takes Shift", gui_keyboard_scan('A'), GUI_KEY_TYPED_SHIFT | 'A');
    host_expect_u32("1", gui_keyboard_scan('1'), '1');
    host_expect_u32("! is Shift and 1", gui_keyboard_scan('!'), GUI_KEY_TYPED_SHIFT | '1');
    host_expect_u32("* is Shift and 8, not the keypad's", gui_keyboard_scan('*'),
                    GUI_KEY_TYPED_SHIFT | '8');
    host_expect_u32("- is the main row's", gui_keyboard_scan('-'), VK_OEM_MINUS);
    host_expect_u32("\\ is OEM 5", gui_keyboard_scan('\\'), VK_OEM_5);
    host_expect_u32(": is Shift and OEM 1", gui_keyboard_scan(':'), GUI_KEY_TYPED_SHIFT | VK_OEM_1);
    host_expect_u32("Enter", gui_keyboard_scan('\r'), VK_RETURN);
    host_expect_u32("a line feed is Ctrl and Enter", gui_keyboard_scan('\n'),
                    GUI_KEY_TYPED_CONTROL | VK_RETURN);
    host_expect_u32("Ctrl+A", gui_keyboard_scan(0x01), GUI_KEY_TYPED_CONTROL | 'A');
    host_expect_u32("Esc before Ctrl+[", gui_keyboard_scan(0x1B), VK_ESCAPE);
    host_expect_u32("nothing types 0x80", gui_keyboard_scan(0x80), GUI_KEY_TYPED_NONE);
}

/* The key states Q119USR gave ToAscii, but "up", in which every key is let go. */
typedef struct
{
    const char *name;
    uint32_t held[2];
    uint32_t toggled;
} AsciiState;

static const AsciiState ascii_states[] = {
    {"none", {0, 0}, 0},          {"shift", {VK_SHIFT, 0}, 0},
    {"ctrl", {VK_CONTROL, 0}, 0}, {"ctrlshift", {VK_SHIFT, VK_CONTROL}, 0},
    {"alt", {VK_MENU, 0}, 0},     {"caps", {0, 0}, VK_CAPITAL},
    {"num", {0, 0}, VK_NUMLOCK},  {"ctrlalt", {VK_CONTROL, VK_MENU}, 0},
};

/*
 * One of ToAscii's rows: eight keys, of each how many characters and which,
 * or "0..". A row the trace leaves out had no character among its sixteen.
 */
static uint32_t ascii_row_wrong(const AsciiState *state, uint32_t row, const char *text)
{
    uint8_t keys[256] = {0};
    uint32_t wrong = 0;

    for (uint32_t index = 0; index < 2; index++) {
        if (state->held[index] != 0) {
            keys[state->held[index]] = GUI_KEY_DOWN;
        }
    }
    if (state->toggled != 0) {
        keys[state->toggled] = 1;
    }
    for (uint32_t index = 0; index < 8; index++) {
        uint32_t vk = row + index;
        uint32_t character = 0;
        char got[4] = "0..";

        if (gui_keyboard_to_ascii(keys, vk, gui_keyboard_map(vk, 0), &character)) {
            snprintf(got, sizeof(got), "1%02X", (unsigned) (character & 0xFFU));
        }
        wrong += strncmp(got, text != NULL ? text + 3U * index : "0..", 3) != 0 ? 1U : 0U;
    }

    return wrong;
}

static void test_to_ascii(void)
{
    static char rows[sizeof(ascii_states) / sizeof(ascii_states[0])][16][25];
    FILE *file = fopen(ASCII_PATH, "rb");
    char line[256];
    uint32_t read = 0;
    uint32_t wrong = 0;
    uint32_t character = 0;
    const uint8_t none[256] = {0};

    host_expect("Q119USR's trace opens", file != NULL);
    if (file == NULL) {
        return;
    }
    while (fgets(line, sizeof(line), file) != NULL) {
        char name[16];
        char text[25];
        unsigned row;

        if (sscanf(line, "Q119USR|asc|s=%15[^|]|vk=%x|t=%24[^\r\n]", name, &row, text) != 3) {
            continue;
        }
        for (size_t index = 0; index < sizeof(ascii_states) / sizeof(ascii_states[0]); index++) {
            if (strcmp(ascii_states[index].name, name) == 0 && row < 256U) {
                memcpy(rows[index][row / 16U], text, sizeof(text));
                read++;
            }
        }
    }
    fclose(file);

    for (size_t index = 0; index < sizeof(ascii_states) / sizeof(ascii_states[0]); index++) {
        for (uint32_t row = 0; row < 16; row++) {
            const char *text = rows[index][row];

            wrong +=
                ascii_row_wrong(&ascii_states[index], row * 16U, text[0] != '\0' ? text : NULL);
        }
    }
    host_expect("the trace's rows were read", read > 40);
    host_expect_u32("ToAscii finds Windows 95's character for every key", wrong, 0);
    host_expect("a key let go has none",
                !gui_keyboard_to_ascii(none, 'A', 0x1EU | GUI_SCAN_RELEASED, &character));
}

void test_gui_keyboard(void)
{
    test_to_ascii();
    test_scan();
    test_vk();
    test_plain_keys();
    test_repeat();
    test_taken();
    test_system_keys();
    test_retrieve();
    test_chars();
    test_num_lock();
    test_async();
    test_from_trace();
    test_names();
}
