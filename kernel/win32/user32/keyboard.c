/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

#include "user32.h"

#include "gui_keyboard.h"
#include "libk.h"
#include "process.h"
#include "thread.h"
#include "user32_internal.h"

/*
 * The keyboard as a program asks about it: the state it has seen, the keys
 * as they are now, and the US layout's names and codes (Q43USER).
 */

/* The size of GetKeyboardLayoutNameA's answer, KL_NAMELENGTH. */
#define LAYOUT_NAME_SIZE 9U

/* The 256 keys as the caller has seen them, which GetKeyState reads one at a time. */
BOOL WINAPI u32_GetKeyboardState(BYTE *lpKeyState)
{
    GuiCall call;
    uint8_t state[GUI_KEY_COUNT];

    gui_gateway_enter(&call, GuiOpKeyboardState);
    memcpy(state, user32_desktop()->key_state, sizeof(state));
    gui_gateway_leave(&call);

    if (!process_copy_out(lpKeyState, state, sizeof(state))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/*
 * The state every program reads is replaced; the keys as they are now are
 * not, so GetAsyncKeyState still tells a key set down here as up (Q43USER,
 * setstate: 'A' set down answers 0xFF80 to GetKeyState and no top bit to
 * GetAsyncKeyState).
 */
BOOL WINAPI u32_SetKeyboardState(const BYTE *lpKeyState)
{
    GuiCall call;
    uint8_t state[GUI_KEY_COUNT];

    if (!process_copy_in(state, lpKeyState, sizeof(state))) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    gui_gateway_enter(&call, GuiOpKeyboardState);
    memcpy(user32_desktop()->key_state, state, sizeof(state));
    gui_gateway_leave(&call);

    return TRUE;
}

/* A key, or a mouse button, as the devices have it now, as a SHORT. */
LONG WINAPI u32_GetAsyncKeyState(LONG vKey)
{
    GuiCall call;

    gui_gateway_enter(&call, GuiOpKeyboardState);

    uint32_t answer = gui_keyboard_async(&user32_desktop()->keyboard, (uint32_t) vKey & 0xFFU);

    gui_gateway_leave(&call);

    return (LONG) (int16_t) answer;
}

/* One layout, the same for every thread. */
DWORD WINAPI u32_GetKeyboardLayout(DWORD idThread)
{
    (void) idThread;

    return GUI_KEYBOARD_LAYOUT;
}

#define HKL_PREV 0U
#define HKL_NEXT 1U

/*
 * The one layout is always the active one: activating it, or the next or the
 * previous, answers it as the layout before; any other is refused with 0
 * (PROVISIONAL: Q100NLS).
 */
DWORD WINAPI u32_ActivateKeyboardLayout(DWORD hkl, DWORD Flags)
{
    (void) Flags;

    return hkl == HKL_PREV || hkl == HKL_NEXT || hkl == GUI_KEYBOARD_LAYOUT ? GUI_KEYBOARD_LAYOUT
                                                                            : 0;
}

/* The one layout, or with no room for it, how many there are (PROVISIONAL: Q100NLS). */
LONG WINAPI u32_GetKeyboardLayoutList(LONG nBuff, DWORD *lpList)
{
    DWORD layout = GUI_KEYBOARD_LAYOUT;

    if (nBuff <= 0) {
        return 1;
    }
    if (!process_copy_out(lpList, &layout, sizeof(layout))) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return 1;
}

BOOL WINAPI u32_GetKeyboardLayoutNameA(char *pwszKLID)
{
    if (!process_copy_out(pwszKLID, GUI_KEYBOARD_LAYOUT_NAME, LAYOUT_NAME_SIZE)) {
        thread_set_last_error(ERROR_NOACCESS);
        return FALSE;
    }

    return TRUE;
}

/* Anything but the type, the subtype and the function keys answers 0 (PROVISIONAL). */
LONG WINAPI u32_GetKeyboardType(LONG nTypeFlag)
{
    switch (nTypeFlag) {
    case 0:
        return GUI_KEYBOARD_TYPE;
    case 1:
        return GUI_KEYBOARD_SUBTYPE;
    case 2:
        return GUI_KEYBOARD_FUNCTION_KEYS;
    default:
        return 0;
    }
}

DWORD WINAPI u32_MapVirtualKeyA(DWORD uCode, DWORD uMapType)
{
    return gui_keyboard_map(uCode, uMapType);
}

/* A SHORT: -1, all bits set, for a character no key types. */
DWORD WINAPI u32_VkKeyScanA(DWORD ch)
{
    uint32_t scan = gui_keyboard_scan((uint8_t) ch);

    return scan == GUI_KEY_TYPED_NONE ? 0xFFFFFFFFU : scan;
}

/*
 * The key state is the one given, not the program's own, and nothing is
 * written for a key that makes no character (Q119USR). A state that cannot be
 * read makes none (PROVISIONAL). No key of a US layout makes two characters,
 * and an open menu changes nothing (PROVISIONAL).
 */
LONG WINAPI u32_ToAscii(DWORD uVirtKey, DWORD uScanCode, const BYTE *lpKeyState, WORD *lpChar,
                        DWORD uFlags)
{
    uint8_t state[GUI_KEY_COUNT];
    uint32_t value;

    (void) uFlags;

    if (!process_copy_in(state, lpKeyState, sizeof(state)) ||
        !gui_keyboard_to_ascii(state, uVirtKey, uScanCode, &value)) {
        return 0;
    }

    WORD character = (WORD) value;

    return process_copy_out(lpChar, &character, sizeof(character)) ? 1 : 0;
}

/*
 * A buffer too small takes what fits, unterminated. A size of 0 or less
 * writes nothing (PROVISIONAL).
 */
LONG WINAPI u32_GetKeyNameTextA(LONG lParam, char *lpString, LONG nSize)
{
    char name[GUI_KEY_NAME_SIZE];
    uint32_t size = nSize <= 0 ? 0 : (uint32_t) nSize;
    uint32_t written =
        gui_keyboard_key_name((uint32_t) lParam, name, size < sizeof(name) ? size : sizeof(name));
    uint32_t copied = written < size ? written + 1U : written;

    if (copied != 0 && !process_copy_out(lpString, name, copied)) {
        thread_set_last_error(ERROR_NOACCESS);
        return 0;
    }

    return (LONG) written;
}
