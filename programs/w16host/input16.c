/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 */

/*
 * What a 16-bit program asks of the keyboard, the pointer and the caret past
 * their messages: the keys' states and what types a character, the pointer's
 * picture and the part of the screen it is kept in, the caret's place and its
 * blinking. The states are USER32's own, one set for both widths.
 */

#include "w16_win32.h"

#include "dos_calls.h"

#define KEY_STATES 256U
#define POINT16_BYTES 4U

/* The 256 key states at @p far, in place; NULL for a bad pointer. */
static BYTE *states_at(W16Host *host, uint32_t far, bool write)
{
    return cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, KEY_STATES, write);
}

cpu_next_t u16_GetKeyboardState(W16Host *host, GuestRegs *regs)
{
    BYTE *states = states_at(host, w16_arg32(host, regs, 0), true);

    if (states != NULL) {
        (void) GetKeyboardState(states);
    }

    return CpuGoOn;
}

cpu_next_t u16_SetKeyboardState(W16Host *host, GuestRegs *regs)
{
    BYTE *states = states_at(host, w16_arg32(host, regs, 0), false);

    if (states != NULL) {
        (void) SetKeyboardState(states);
    }

    return CpuGoOn;
}

cpu_next_t u16_GetAsyncKeyState(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetAsyncKeyState((int16_t) w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* VkKeyScan(uChar): the key and the shifts that type an ANSI character. */
cpu_next_t kb16_VkKeyScan(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) VkKeyScanA((char) (w16_arg16(host, regs, 0) & 0xFFU)));

    return CpuGoOn;
}

#define KEY_GOES_UP 0x8000U
#define KEY_EXTENDED 0x0100U

/*
 * USER's keybd_event, called by registers: AL the key, AH 80h as it goes up,
 * BL its scan code, BH 1 for one of the second set, DI:SI for the program.
 */
cpu_next_t u16_Keybd_Event(W16Host *host, GuestRegs *regs)
{
    DWORD flags = ((regs->eax & KEY_GOES_UP) != 0 ? KEYEVENTF_KEYUP : 0U) |
                  ((regs->ebx & KEY_EXTENDED) != 0 ? KEYEVENTF_EXTENDEDKEY : 0U);

    keybd_event((BYTE) regs->eax, (BYTE) regs->ebx, flags,
                (regs->edi & 0xFFFFU) << 16 | (regs->esi & 0xFFFFU));

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* USER's mouse_event: AX the flags, BX and CX how far or where, DX the buttons, DI:SI for the
 * program. */
cpu_next_t u16_Mouse_Event(W16Host *host, GuestRegs *regs)
{
    bool place = (regs->eax & MOUSEEVENTF_ABSOLUTE) != 0;
    uint16_t x = (uint16_t) regs->ebx;
    uint16_t y = (uint16_t) regs->ecx;

    mouse_event(regs->eax & 0xFFFFU, place ? x : (DWORD) (int16_t) x,
                place ? y : (DWORD) (int16_t) y, regs->edx & 0xFFFFU,
                (regs->edi & 0xFFFFU) << 16 | (regs->esi & 0xFFFFU));

    return cpu_far_return(host->vm, regs, 0) ? CpuGoOn : CpuStop;
}

/* MapVirtualKey(uKeyCode, fuMapType). */
cpu_next_t kb16_MapVirtualKey(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) MapVirtualKeyA(w16_arg16(host, regs, 2), w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

/* GetKeyNameText(lParam, lpszBuffer, cbMaxKey): the name's length, and an empty one for no key. */
cpu_next_t kb16_GetKeyNameText(W16Host *host, GuestRegs *regs)
{
    int size = (int16_t) w16_arg16(host, regs, 0);
    uint32_t far = w16_arg32(host, regs, 2);
    char *name = size > 0 ? cpu_host_at(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK,
                                        (uint32_t) size, true)
                          : NULL;
    int length = 0;

    if (name != NULL) {
        /* Our USER32 leaves a name that it cuts without its NUL, so it is told of a byte less. */
        length = size > 1 ? GetKeyNameTextA((LONG) w16_arg32(host, regs, 6), name, size - 1) : 0;
        name[length] = '\0';
    }
    w16_set_ax(regs, (uint16_t) length);

    return CpuGoOn;
}

/* ToAscii(wVirtKey, wScanCode, lpKeyState, lpdwTransKey, fuState): what it types is a word. */
cpu_next_t kb16_ToAscii(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 2);
    const BYTE *keys = states_at(host, w16_arg32(host, regs, 6), false);
    WORD typed = 0;
    int count = keys != NULL ? ToAscii(w16_arg16(host, regs, 12), w16_arg16(host, regs, 10), keys,
                                       &typed, w16_arg16(host, regs, 0))
                             : 0;

    (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, &typed,
                     sizeof(typed));
    w16_set_ax(regs, (uint16_t) count);

    return CpuGoOn;
}

/* GetKeyboardType(fnKeybInfo): its type, the maker's own number, its function keys. */
cpu_next_t kb16_GetKeyboardType(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, (uint16_t) GetKeyboardType(w16_arg16(host, regs, 0)));

    return CpuGoOn;
}

cpu_next_t kb16_GetKBCodePage(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, (uint16_t) GetOEMCP());

    return CpuGoOn;
}

cpu_next_t u16_GetDoubleClickTime(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, (uint16_t) GetDoubleClickTime());

    return CpuGoOn;
}

cpu_next_t u16_GetCursor(W16Host *host, GuestRegs *regs)
{
    w16_set_ax(regs, w16_object16(host, W16HandleIcon, (uint32_t) (uintptr_t) GetCursor()));

    return CpuGoOn;
}

/* ClipCursor(lpRect): kept in a rectangle of the screen, or with NULL let go. */
cpu_next_t u16_ClipCursor(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    RECT rect;

    if (far == 0) {
        (void) ClipCursor(NULL);
    } else if (w16_read_rect(host, far, &rect)) {
        (void) ClipCursor(&rect);
    }

    return CpuGoOn;
}

/* GetCaretPos(lpPoint): a POINT16. */
cpu_next_t u16_GetCaretPos(W16Host *host, GuestRegs *regs)
{
    uint32_t far = w16_arg32(host, regs, 0);
    POINT point = {0, 0};

    if (GetCaretPos(&point)) {
        const uint8_t point16[POINT16_BYTES] = {(uint8_t) point.x, (uint8_t) (point.x >> 8),
                                                (uint8_t) point.y, (uint8_t) (point.y >> 8)};

        (void) cpu_write(host->vm, (uint16_t) (far >> 16), far & DOS_OFFSET_MASK, point16,
                         sizeof(point16));
    }

    return CpuGoOn;
}

cpu_next_t u16_GetCaretBlinkTime(W16Host *host, GuestRegs *regs)
{
    (void) host;
    w16_set_ax(regs, (uint16_t) GetCaretBlinkTime());

    return CpuGoOn;
}

cpu_next_t u16_SetCaretBlinkTime(W16Host *host, GuestRegs *regs)
{
    (void) SetCaretBlinkTime(w16_arg16(host, regs, 0));

    return CpuGoOn;
}
