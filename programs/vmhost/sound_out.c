/*
 * Copyright 2026 Davide Bettio <davide@uninstall.it>
 *
 * SPDX-License-Identifier: Apache-2.0 OR LGPL-2.1-or-later
 *
 * STYLE EXCEPTION: this is a Windows program's, not kernel code. It is built
 * by a different compiler for a different target and keeps the Windows
 * spelling of the API it calls.
 */

#include "sound_out.h"

#include "win32.h"

/* kernel/win32/user_startup.h, which a program does not include. */
#define FM_CALL 0xF0F0UL
#define FM_VOICES 0UL
#define FM_OPEN 1UL
#define FM_WRITE 2UL
#define FM_CLOSE 3UL
#define FM_OK 0UL

static DWORD fm_call(DWORD operation, DWORD first, DWORD second, DWORD *value)
{
    DWORD id = FM_CALL;
    DWORD op = operation;
    DWORD out = first;
    DWORD other = second;

    __asm__ __volatile__("int $0x30"
                         : "+a"(id), "+c"(op), "+d"(out), "+b"(other)
                         :
                         : "memory", "cc");
    *value = out;

    return id;
}

uint32_t sound_fm_open(void)
{
    DWORD voices;
    DWORD none;

    if (fm_call(FM_OPEN, 0, 0, &none) != FM_OK || fm_call(FM_VOICES, 0, 0, &voices) != FM_OK) {
        return 0;
    }

    return voices;
}

bool sound_fm_write(uint16_t number, uint8_t value)
{
    DWORD write = (DWORD) number << 8 | value;
    DWORD taken = 0;

    while (fm_call(FM_WRITE, (DWORD) &write, 1, &taken) == FM_OK) {
        if (taken != 0) {
            return true;
        }
        /* The driver has a thousand writes to give the chip first: some milliseconds. */
        Sleep(1);
    }

    return false;
}

void sound_fm_close(void)
{
    DWORD none;

    (void) fm_call(FM_CLOSE, 0, 0, &none);
}
