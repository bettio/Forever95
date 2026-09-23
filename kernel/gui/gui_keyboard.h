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

/*
 * The keyboard as it is now, as the devices report it: what the router
 * decides each message from. A program reads another state, the one
 * advanced as it retrieves its key messages (gui_keyboard_retrieve).
 */
typedef struct GuiKeyboard
{
    uint8_t state[GUI_KEY_COUNT];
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
 * down before it (always, for a release), and its repeat count 1.
 *
 * @return false for a key that makes no message: no virtual key
 */
bool gui_keyboard_apply(GuiKeyboard *keyboard, const InputKeyEvent *event, GuiKeyStroke *out);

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

/**
 * @brief Whether a message is one of the four a key makes
 */
bool gui_keyboard_is_key_message(uint32_t message);

#ifdef __cplusplus
}
#endif

#endif /* _GUI_KEYBOARD_H_ */
