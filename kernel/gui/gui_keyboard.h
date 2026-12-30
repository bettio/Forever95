/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#ifndef _GUI_KEYBOARD_H_
#define _GUI_KEYBOARD_H_

#ifdef __cplusplus
extern "C" {
#endif

#include <stdbool.h>
#include <stdint.h>

#include "input_event.h"
#include "user32_abi.h"

/*
 * The keyboard as the window system follows it (ADR-087). Devices name keys
 * by their HID usage; here each becomes the virtual key a US layout gives it
 * (FOREVER95_CHOICE: there is no layout engine, documents/11 §17), and the
 * message it makes is decided, with the lParam Windows 95 builds (Q13KEYS).
 *
 * A key state is 256 bytes, one per virtual key, as GetKeyState reads it:
 * GUI_KEY_DOWN while it is held, and GUI_KEY_TOGGLED flipped by every press,
 * of any key, not only the lock keys. Windows 95 keeps no state for left and
 * right Shift, Ctrl or Alt apart, so neither does this.
 */
#define GUI_KEY_COUNT 256U
#define GUI_KEY_DOWN 0x80U
#define GUI_KEY_TOGGLED 0x01U

/* The fields of a key message's lParam. */
#define GUI_KEY_REPEAT_MASK 0x0000FFFFU
#define GUI_KEY_SCAN_SHIFT 16U
#define GUI_KEY_EXTENDED (1U << 24)
#define GUI_KEY_CONTEXT (1U << 29)
#define GUI_KEY_PREVIOUS (1U << 30)
#define GUI_KEY_TRANSITION (1U << 31)

/* What GetKeyboardType answers for the type, its subtype and the function keys (Q43USER). */
#define GUI_KEYBOARD_TYPE 4U
#define GUI_KEYBOARD_SUBTYPE 0U
#define GUI_KEYBOARD_FUNCTION_KEYS 12U

/* The US layout, as GetKeyboardLayout and GetKeyboardLayoutNameA name it (Q43USER). */
#define GUI_KEYBOARD_LAYOUT 0x04090409U
#define GUI_KEYBOARD_LAYOUT_NAME "00000409"

/* MapVirtualKeyA's three ways; a fourth, and anything past it, answers 0 (Q43USER). */
#define GUI_KEYBOARD_VK_TO_SCAN 0U
#define GUI_KEYBOARD_SCAN_TO_VK 1U
#define GUI_KEYBOARD_VK_TO_CHAR 2U

/* The bit of a key message's lParam that asks GetKeyNameTextA not to tell left from right. */
#define GUI_KEY_DONT_CARE (1U << 25)

/* Room for the longest key name, "Right Windows", and its terminator. */
#define GUI_KEY_NAME_SIZE 16U

/*
 * The keyboard as it is now, as the devices report it: what the router
 * decides each message from. A program reads another state, the one
 * advanced as it retrieves its key messages (gui_keyboard_retrieve).
 */
typedef struct GuiKeyboard
{
    /* The mouse's buttons are here too, by their virtual keys, as GetAsyncKeyState reads them. */
    uint8_t state[GUI_KEY_COUNT];
    /* One bit a key: pressed since GetAsyncKeyState last asked about it. */
    uint8_t pressed[GUI_KEY_COUNT / 8U];
    /* One bit a key: its last press was a hot key's, which no window was told of. */
    uint8_t taken[GUI_KEY_COUNT / 8U];
    /* Alt went down and no other key has since; its release is a system key. */
    bool alt_alone;
} GuiKeyboard;

/* What one key event becomes. */
typedef struct GuiKeyStroke
{
    /* WM_KEYDOWN, WM_KEYUP, WM_SYSKEYDOWN or WM_SYSKEYUP. */
    uint32_t message;
    uint32_t vk;
    uint32_t lparam;
} GuiKeyStroke;

/**
 * @brief Nothing held and nothing toggled
 */
void gui_keyboard_init(GuiKeyboard *keyboard);

/**
 * @brief The virtual key a usage gives on a US layout, or 0 for none
 *
 * @param num_lock Whether Num Lock is on, which makes the keypad's keys
 *                 digits rather than the cursor keys
 */
uint32_t gui_keyboard_vk(uint16_t usage, bool num_lock);

/**
 * @brief A usage that gives a virtual key, with Num Lock on, or 0 for none
 *
 * For a program that says which key was pressed by its virtual key, as
 * keybd_event does.
 */
uint16_t gui_keyboard_usage(uint32_t vk);

/**
 * @brief Follow one key event and say what message it makes
 *
 * A system key is one pressed with Alt held and Ctrl not, F10, or Alt
 * released with no key pressed since it went down; Alt released after
 * another key is a plain WM_KEYUP (Q13KEYS). The lParam's context bit is
 * whether Alt is held after the event, its previous bit whether the key was
 * down before it (always, for a release), as far as the windows were told,
 * and its repeat count 1.
 *
 * @return false for a key that makes no message: no virtual key
 */
bool gui_keyboard_apply(GuiKeyboard *keyboard, const InputKeyEvent *event, GuiKeyStroke *out);

/**
 * @brief The press just applied is a hot key's: no window is told of it
 *
 * The key's next message says that it was up before, its release too
 * (Q113HOTM, hot: 0x80570001).
 */
void gui_keyboard_take(GuiKeyboard *keyboard, uint32_t vk);

/**
 * @brief Advance a key state past a key message retrieved
 *
 * A press not already held flips the key's toggle; a repeat does not.
 * Anything but a key message changes nothing.
 */
void gui_keyboard_retrieve(uint8_t *state, uint32_t message, uint32_t vk, uint32_t lparam);

/**
 * @brief The character a key makes in a key state, as TranslateMessage asks
 *
 * CP1252 on a US layout: Shift, and Caps Lock for letters, choose the
 * upper case; Ctrl makes a letter a control character and most other keys
 * nothing; Alt changes nothing, its character going as WM_SYSCHAR.
 *
 * @return false when the key makes no character
 */
bool gui_keyboard_char(const uint8_t *state, uint32_t vk, uint32_t *char_out);

/* The bit of ToAscii's scan code that tells a key let go. */
#define GUI_SCAN_RELEASED 0x8000U

/**
 * @brief The character a key makes in a key state, as ToAscii answers it
 *
 * Most keys as gui_keyboard_char has them. Escape and Cancel make theirs with
 * no other key held, the keypad's digits with none but a lock on, and Ctrl
 * with Shift makes the letters' control characters and two more (Q119USR).
 *
 * @return false when the key makes no character, or is let go
 */
bool gui_keyboard_to_ascii(const uint8_t *state, uint32_t vk, uint32_t scan, uint32_t *char_out);

/**
 * @brief Whether a message is one of the four a key makes
 */
bool gui_keyboard_is_key_message(uint32_t message);

/**
 * @brief Follow a mouse button, by its virtual key, as the devices report it
 *
 * Pressing it is remembered for GetAsyncKeyState, as a key's press is.
 */
void gui_keyboard_button(GuiKeyboard *keyboard, uint32_t vk, bool down);

/**
 * @brief GetAsyncKeyState's answer, as a SHORT
 *
 * The top bit while the key is down now, the low bit when it was pressed
 * since the last time this was asked about it, which asking forgets
 * (Q43USER, shift: 0x8001 and then 0x8000 with Shift held).
 */
uint32_t gui_keyboard_async(GuiKeyboard *keyboard, uint32_t vk);

/**
 * @brief MapVirtualKeyA's answer on a US layout, or 0 for none
 *
 * A virtual key maps to the scan code of the key that gives it without
 * the extended prefix, so the keypad's '/' has none, and to the character
 * it makes unshifted, a letter's capital, where the keypad's digits make
 * none (Q43USER). A scan code maps to the virtual key its key gives with Num
 * Lock off.
 */
uint32_t gui_keyboard_map(uint32_t code, uint32_t mode);

/* VkKeyScanA's modifier bits, in its answer's high byte. */
#define GUI_KEY_TYPED_SHIFT 0x0100U
#define GUI_KEY_TYPED_CONTROL 0x0200U
#define GUI_KEY_TYPED_NONE 0xFFFFU

/**
 * @brief VkKeyScanA's answer on a US layout: the key that types @p character
 *        in the low byte, Shift or Ctrl with it in the high, GUI_KEY_TYPED_NONE
 *        for none
 *
 * The main keys are searched before the keypad, each plain, then with Shift,
 * then with Ctrl, as a US layout's tables are (PROVISIONAL: not measured).
 */
uint32_t gui_keyboard_scan(uint8_t character);

/**
 * @brief A key's name, from a key message's lParam, as GetKeyNameTextA gives it
 *
 * The name is Windows 95's for the key's scan code, extended or not, or
 * else the character the key makes. At most @p size characters are written,
 * the terminator only when it fits (Q43USER, kn_short: 1 for a size of 1).
 *
 * @return the number of characters written, 0 for a key without a name
 */
uint32_t gui_keyboard_key_name(uint32_t lparam, char *out, uint32_t size);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_KEYBOARD_H_ */
