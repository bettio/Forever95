/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_gateway.h"
#include "gui_keyboard.h"
#include "panic.h"
#include "process.h"
#include "user32_internal.h"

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
