/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program, not kernel code. It is built by a
 * different compiler for a different target and keeps the Windows spelling of
 * the API it calls.
 */

#include "held_keys.h"

#define SCAN_MASK 0x7FU
#define SCAN_SHIFT 16
#define EXTENDED_BIT (1UL << 24)
#define SCAN_LEFT_SHIFT 0x2AU
#define SCAN_RIGHT_SHIFT 0x36U
#define SCAN_CTRL 0x1DU
#define SCAN_ALT 0x38U

/* The keys the program was given down and not yet up, by extension and scan code. */
static BYTE held[2][SCAN_MASK + 1U];

/* The virtual key each of those was, for its release. */
static BYTE held_key[2][SCAN_MASK + 1U];

DWORD held_keys_state(BOOL extended)
{
    DWORD state = extended ? ENHANCED_KEY : 0;

    if (held[0][SCAN_LEFT_SHIFT] || held[0][SCAN_RIGHT_SHIFT]) {
        state |= SHIFT_PRESSED;
    }
    if (held[0][SCAN_CTRL]) {
        state |= LEFT_CTRL_PRESSED;
    }
    if (held[1][SCAN_CTRL]) {
        state |= RIGHT_CTRL_PRESSED;
    }
    if (held[0][SCAN_ALT]) {
        state |= LEFT_ALT_PRESSED;
    }
    if (held[1][SCAN_ALT]) {
        state |= RIGHT_ALT_PRESSED;
    }
    if ((GetKeyState(VK_NUMLOCK) & 1) != 0) {
        state |= NUMLOCK_ON;
    }
    if ((GetKeyState(VK_SCROLL) & 1) != 0) {
        state |= SCROLLLOCK_ON;
    }
    if ((GetKeyState(VK_CAPITAL) & 1) != 0) {
        state |= CAPSLOCK_ON;
    }

    return state;
}

static void give(held_keys_taker_t taker, WORD key, UINT scan, BOOL extended, BOOL down)
{
    INPUT_RECORD record;

    held[extended ? 1 : 0][scan] = (BYTE) down;
    held_key[extended ? 1 : 0][scan] = (BYTE) (down ? key : 0);
    record.EventType = KEY_EVENT;
    record.Event.KeyEvent.bKeyDown = down;
    record.Event.KeyEvent.wRepeatCount = 1;
    record.Event.KeyEvent.wVirtualKeyCode = key;
    record.Event.KeyEvent.wVirtualScanCode = (WORD) scan;
    record.Event.KeyEvent.uChar.UnicodeChar = 0;
    record.Event.KeyEvent.dwControlKeyState = held_keys_state(extended);
    (void) taker(&record);
}

void held_keys_give(const MSG *message, held_keys_taker_t taker)
{
    BOOL down = message->message == WM_KEYDOWN || message->message == WM_SYSKEYDOWN;
    UINT scan = (UINT) ((message->lParam >> SCAN_SHIFT) & SCAN_MASK);
    BOOL extended = (message->lParam & EXTENDED_BIT) != 0;

    if (down || held[extended ? 1 : 0][scan]) {
        give(taker, (WORD) message->wParam, scan, extended, down);
    }
}

void held_keys_release(held_keys_taker_t taker)
{
    for (UINT side = 0; side < 2; side++) {
        for (UINT scan = 0; scan <= SCAN_MASK; scan++) {
            if (held[side][scan]) {
                give(taker, held_key[side][scan], scan, side != 0, FALSE);
            }
        }
    }
}
