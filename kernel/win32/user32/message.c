/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "codepage.h"
#include "gui_gateway.h"
#include "gui_keyboard.h"
#include "panic.h"
#include "process.h"
#include "user32_internal.h"

/* lParam's bits a key message carries: the scan code, the extended key, Alt held, a repeat. */
#define KEY_SCAN(lparam) (((lparam) >> 16) & 0xFFU)
#define KEY_EXTENDED 0x01000000U
#define KEY_ALT_HELD 0x20000000U
#define KEY_WAS_DOWN 0x40000000U

/* The digit a keypad key makes by its scan code, Num Lock or not, or -1. */
static int32_t keypad_digit(uint32_t lparam)
{
    static const int8_t digits[] = {7, 8, 9, -1, 4, 5, 6, -1, 1, 2, 3, 0};
    uint32_t scan = KEY_SCAN(lparam);

    if ((lparam & KEY_EXTENDED) != 0 || scan < 0x47U || scan > 0x52U) {
        return -1;
    }

    return digits[scan - 0x47U];
}

/*
 * Alt held while digits are typed on the numeric keypad makes the
 * character of their number as Alt is let go, sent with the release's
 * lParam: WM_CHAR 2 for Alt with the keypad's 2, which is Down with Num
 * Lock off (Q33COMBO, altdn_d; altup_d: 8 for Up). A number with a leading
 * 0 is a 1252 character, any other one of code page 437's, made 1252
 * (PROVISIONAL: only control codes were measured, which neither changes).
 * True when the message was one of Alt's or a keypad digit's, which then
 * makes no character of its own.
 */
static bool alt_number(const GuiCall *call, const MSG *message)
{
    User32Desktop *state = user32_desktop();
    int32_t digit = keypad_digit(message->lParam);

    if (message->message == WM_SYSKEYDOWN && message->wParam == VK_MENU) {
        if ((message->lParam & KEY_WAS_DOWN) == 0) {
            state->alt_digits = 0;
            state->alt_number = 0;
            state->alt_leading_zero = false;
        }
        return true;
    }
    if (message->message == WM_SYSKEYDOWN && (message->lParam & KEY_ALT_HELD) != 0 && digit >= 0) {
        if ((message->lParam & KEY_WAS_DOWN) == 0) {
            state->alt_leading_zero =
                state->alt_leading_zero || (state->alt_digits == 0 && digit == 0);
            state->alt_number = state->alt_number * 10U + (uint32_t) digit;
            state->alt_digits++;
        }
        return true;
    }
    if (message->message == WM_SYSKEYDOWN || message->message == WM_KEYDOWN) {
        state->alt_digits = 0;
        return false;
    }
    if ((message->message == WM_KEYUP || message->message == WM_SYSKEYUP) &&
        message->wParam == VK_MENU && state->alt_digits != 0) {
        uint8_t byte = (uint8_t) state->alt_number;
        uint16_t unicode = byte;
        MSG character = *message;

        if (!state->alt_leading_zero && byte >= 0x80U &&
            !(codepage_to_unicode(437, byte, &unicode) &&
              codepage_from_unicode(1252, unicode, &byte))) {
            byte = '?';
        }
        state->alt_digits = 0;
        character.message = WM_CHAR;
        character.wParam = byte;
        (void) user32_post(call, &character);
        return true;
    }

    return false;
}

/*
 * The one place characters are made (documents/11 §12). A press that makes
 * one posts it to the same window, WM_CHAR, or WM_SYSCHAR for a system
 * key's, with the press's own lParam; it is the next message retrieved,
 * before a release already waiting as input. The character is the key's in
 * the state the program has seen, the press just retrieved included. The
 * answer is TRUE for every key message, press or release, whether or not a
 * character came of it, and FALSE for anything else (Q13KEYS).
 */
bool user32_translate(const GuiCall *call, const MSG *message)
{
    uint32_t value = 0;

    if (!gui_keyboard_is_key_message(message->message)) {
        return false;
    }

    if (alt_number(call, message)) {
        return true;
    }
    if ((message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN) &&
        message->wParam < GUI_KEY_COUNT &&
        gui_keyboard_char(user32_desktop()->key_state, message->wParam, &value)) {
        MSG character = *message;

        character.message = message->message == WM_KEYDOWN ? WM_CHAR : WM_SYSCHAR;
        character.wParam = value;
        (void) user32_post(call, &character);
    }

    return true;
}

BOOL WINAPI u32_TranslateMessage(const MSG *lpMsg)
{
    GuiCall call;
    MSG message;
    BOOL translated = FALSE;

    gui_gateway_enter(&call, GuiOpTranslateMessage);

    if (process_copy_in(&message, lpMsg, sizeof(message))) {
        translated = user32_translate(&call, &message) ? TRUE : FALSE;
    }

    gui_gateway_leave(&call);

    return translated;
}

void user32_class_probe(void)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpClassProbe);
    gui_gateway_block(&call);
    panic("a GUI query blocked and the gateway let it");
}
